#include "pdf_export.hpp"

#include "drawing_pages.hpp"
#include "instructor/core/fixtures.hpp"
#include "instructor/core/needed.hpp"
#include "step_sheet.hpp"

#include <QCoreApplication>
#include <QPageLayout>
#include <QPainter>
#include <QPdfWriter>
#include <QSaveFile>
#include <QStringList>
#include <QTextDocument>

#include <algorithm>
#include <map>
#include <utility>

namespace instructor::desktop {

namespace {

constexpr int kDotsPerInch = 300;
constexpr double kPaperMargin = 8.0; // Millimeters. Most printers cannot print closer to the edge.
constexpr int kFooter = 40;          // In units of the sheet, like all lengths below
constexpr int kDrawingPixels = 4000; // Of the longer side. On paper, small text of a drawing stays readable.

QString Tr(const char* text) {
    return QCoreApplication::translate("PdfExport", text);
}

QPageLayout Paper(QPageSize::PageSizeId size, QPageLayout::Orientation orientation) {
    return {QPageSize(size), orientation, QMarginsF(kPaperMargin, kPaperMargin, kPaperMargin, kPaperMargin), QPageLayout::Millimeter};
}

/// Begins the pages and numbers them. The painter always has the units of a sheet, whose corner is at the margin.
class Book {
public:
    Book(QIODevice& to, const PdfPages& pages, SheetLook look) : writer_(&to), pages_(pages), look_(std::move(look)) {
        writer_.setTitle(pages.name);
        writer_.setCreator(QStringLiteral("Instructor"));
        writer_.setResolution(kDotsPerInch);
    }

    /// False when the file cannot be written.
    bool NextPage(QPageLayout::Orientation orientation = QPageLayout::Landscape) {
        writer_.setPageLayout(Paper(pages_.paper, orientation)); // Counts for the page that begins now
        const bool isGood = number_ == 0 ? painter_.begin(&writer_) : writer_.newPage();
        if (!isGood) {
            return false;
        }
        ++number_;
        painter_.resetTransform();
        const double scale = writer_.width() / static_cast<double>(kSheetWidth);
        painter_.scale(scale, scale);
        height_ = writer_.height() / scale;
        painter_.setPen(look_.ink);
        QFont font = painter_.font();
        if (!look_.font.isEmpty()) {
            font.setFamily(look_.font);
        }
        font.setPixelSize(20);
        font.setBold(false);
        painter_.setFont(font);
        painter_.drawText(QRectF(kSheetMargin, height_ - kFooter, kSheetWidth - 2 * kSheetMargin, kFooter), Qt::AlignRight | Qt::AlignBottom,
                          Tr("%1, page %2").arg(pages_.name).arg(number_));
        painter_.translate(kSheetMargin, 0);
        return true;
    }

    [[nodiscard]] QPainter& Painter() { return painter_; }
    [[nodiscard]] const QString& Name() const { return pages_.name; }
    [[nodiscard]] const SheetLook& Look() const { return look_; }
    /// Without the footer
    [[nodiscard]] double Height() const { return height_ - kFooter - 10; }
    bool Finish() { return painter_.end(); }

private:
    QPdfWriter writer_;
    QPainter painter_;
    PdfPages pages_;
    SheetLook look_;
    double height_ = 0.0;
    int number_ = 0;
};

void DrawInto(QPainter& painter, const QImage& picture, const QSizeF& room) {
    if (!picture.isNull()) {
        const QSizeF size = QSizeF(picture.size()).scaled(room, Qt::KeepAspectRatio);
        painter.drawImage(QRectF(QPointF(0, 0), size), picture);
    }
}

/// A title, a picture on the left, and text on the right, which goes on over more pages when it has to
bool WritePages(Book& book, const QString& title, const QString& under, const QImage& picture, QTextDocument& text) {
    int page = 0;
    int pages = 1;
    do {
        if (!book.NextPage()) {
            return false;
        }
        auto& painter = book.Painter();
        const int top = DrawSheetTitle(painter, book.Look(), page == 0 ? title : Tr("%1 (continued)").arg(title), under) + kSheetMargin;
        const QSizeF room(kSheetTextWidth, book.Height() - top);
        if (page == 0) {
            text.setPageSize(room); // Breaks between lines, and not through them
            pages = text.pageCount();
        }
        painter.translate(0, top);
        DrawInto(painter, picture, {kSheetViewWidth, room.height()});
        painter.translate(kSheetViewWidth + kSheetMargin, 0);
        DrawSheetText(painter, text, book.Look(), QRectF(0, page * text.pageSize().height(), room.width(), text.pageSize().height()));
    } while (++page < pages);
    return true;
}

QString Paragraph(const QString& html) {
    return QStringLiteral("<p>%1</p>").arg(html);
}

QString OverviewHtml(const core::Project& project) {
    const auto needed = core::NeededFor(project.steps);
    QString html = NotShownHtml(project);
    if (const auto fixtures = core::FixtureNames(project.model); !fixtures.empty()) {
        html += QStringLiteral("<p><b>%1</b></p>").arg(Tr("Fixtures"));
        for (const auto& name : fixtures) {
            html += Paragraph(QString::fromStdString(name).toHtmlEscaped());
        }
    }
    if (!needed.tools.empty()) {
        html += QStringLiteral("<p><b>%1</b></p>").arg(Tr("Tools"));
        for (const auto& tool : needed.tools) {
            html += Paragraph(Counted(tool.count, {tool.name, tool.setting}));
        }
    }
    if (!needed.fasteners.empty()) {
        html += QStringLiteral("<p><b>%1</b></p>").arg(Tr("Fasteners"));
        for (const auto& each : needed.fasteners) {
            html += Paragraph(Counted(each.count, {each.name, each.size, each.torque}));
        }
    }
    html += QStringLiteral("<p><b>%1</b></p>").arg(Tr("Steps"));
    const auto all = project.StepsAt({}, {});
    for (const auto i : all) {
        if (const auto phase = project.PhaseStartingAt(all, i); !phase.empty()) {
            html += QStringLiteral("<p><b>%1</b></p>").arg(QString::fromStdString(phase).toHtmlEscaped());
        }
        html += Paragraph(QStringLiteral("%1. %2").arg(i + 1).arg(QString::fromStdString(project.steps[i].title).toHtmlEscaped()));
    }
    return html;
}

struct LinkedPage {
    QString caption;
    QStringList steps;
};

/// The pages of drawings that the steps begin with, each only once
std::map<std::pair<std::string, int>, LinkedPage> LinkedPages(const core::Project& project) {
    std::map<std::pair<std::string, int>, LinkedPage> all;
    for (std::size_t i = 0; i < project.steps.size(); ++i) {
        for (const auto& each : project.steps[i].attachments) {
            if (each.kind == core::MediaKind::Drawing && project.media.contains(each.media)) {
                auto& linked = all[{each.media, each.page}];
                if (linked.caption.isEmpty()) {
                    linked.caption = QString::fromStdString(each.caption.empty() ? each.media : each.caption);
                }
                linked.steps << QString::number(i + 1);
            }
        }
    }
    return all;
}

bool WriteDrawings(Book& book, const core::Project& project) {
    for (const auto& [place, linked] : LinkedPages(project)) {
        const shared::DrawingPages pages(project.media.at(place.first));
        const QImage picture = pages.Render(std::clamp(place.second, 1, std::max(1, pages.Count())), kDrawingPixels);
        if (picture.isNull()) {
            continue;
        }
        if (!book.NextPage(picture.height() > picture.width() ? QPageLayout::Portrait : QPageLayout::Landscape)) {
            return false;
        }
        auto& painter = book.Painter();
        const int top = DrawSheetTitle(painter, book.Look(), linked.caption, Tr("For step %1").arg(linked.steps.join(QStringLiteral(", ")))) + kSheetMargin / 2;
        painter.translate(0, top);
        DrawInto(painter, picture, {kSheetWidth - 2.0 * kSheetMargin, book.Height() - top});
    }
    return true;
}

bool WriteAll(Book& book, const core::Project& project, const std::vector<QImage>& views) {
    QTextDocument overview;
    StyleSheetText(overview, book.Look());
    overview.setHtml(OverviewHtml(project));
    if (!WritePages(book, book.Name(), Tr("Work instruction with %1 steps").arg(project.steps.size()), views.empty() ? QImage() : views.back(), overview)) {
        return false;
    }
    for (std::size_t i = 0; i < project.steps.size(); ++i) {
        QTextDocument text;
        StyleSheetText(text, book.Look());
        WriteStepText(project, project.steps[i], text);
        const QString name = QStringLiteral("%1. %2").arg(i + 1).arg(QString::fromStdString(project.steps[i].title));
        const QString number = Tr("Step %1 of %2").arg(i + 1).arg(project.steps.size());
        const auto* phase = project.PhaseOf(project.steps[i]);
        const QString under = phase ? Tr("%1, step %2 of %3").arg(QString::fromStdString(phase->name)).arg(i + 1).arg(project.steps.size()) : number;
        if (!WritePages(book, name, under, i < views.size() ? views[i] : QImage(), text)) {
            return false;
        }
    }
    return WriteDrawings(book, project) && book.Finish();
}

} // namespace

QString ExportPdf(const core::Project& project, const std::vector<QImage>& views, const QString& path, const PdfPages& pages) {
    QSaveFile file(path); // A failure leaves the old file as it was.
    if (!file.open(QIODevice::WriteOnly)) {
        return Tr("The file cannot be written there. It may be open in another program.");
    }
    bool isGood = false;
    {
        Book book(file, pages, SheetLookOf(project.look));
        isGood = WriteAll(book, project, views);
    }
    return isGood && file.commit() ? QString() : Tr("The file could not be written. The disk may be full.");
}

} // namespace instructor::desktop
