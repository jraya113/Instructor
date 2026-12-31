#include "step_sheet.hpp"

#include "instructor/checklists/run.hpp"
#include "instructor/core/fixtures.hpp"
#include "instructor/core/step_sight.hpp"
#include "media_file.hpp"

#include <QAbstractTextDocumentLayout>
#include <QColor>
#include <QCoreApplication>
#include <QFont>
#include <QPainter>
#include <QStringList>
#include <QTextDocument>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <vector>

namespace instructor::desktop {

namespace {

constexpr int kFontPixels = 24;
constexpr int kTitlePixels = 38;
constexpr QSize kToolPicture{96, 72};

QString Tr(const char* text) {
    return QCoreApplication::translate("StepSheet", text);
}

/// Text of this size in the font of the look
QFont FontOf(const SheetLook& look, QFont font, int pixels) {
    if (!look.font.isEmpty()) {
        font.setFamily(look.font);
    }
    font.setPixelSize(static_cast<int>(std::lround(pixels * look.textScale)));
    return font;
}

QString Escaped(const std::string& text) {
    return QString::fromStdString(text).toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
}

QString NoteHtml(const core::Note& note) {
    QString before;
    QString color = QStringLiteral("#eef1f5");
    switch (note.kind) {
    case core::NoteKind::Info: break;
    case core::NoteKind::Check: before = Tr("Check: "); break;
    case core::NoteKind::Caution:
        before = Tr("Caution: ");
        color = QStringLiteral("#fdeebf");
        break;
    case core::NoteKind::Warning:
        before = Tr("Warning: ");
        color = QStringLiteral("#fbd5d2");
        break;
    }
    QString text = Escaped(note.text);
    if (const auto limits = note.question ? checklists::LimitsOf(*note.question) : std::string(); !limits.empty()) {
        text += (text.isEmpty() ? QString() : QStringLiteral("<br>")) + Escaped(limits);
    }
    return QStringLiteral("<table width=\"100%\" cellpadding=\"12\" bgcolor=\"%1\"><tr><td style=\"color:%4\"><b>%2</b>%3</td></tr></table>")
        .arg(color, before, text, QString::fromUtf8(core::kNoteInk.data(), static_cast<qsizetype>(core::kNoteInk.size())));
}

/// Writes the text of a step as HTML. Its pictures are resources of the document.
class SheetText {
public:
    SheetText(const core::Project& project, QTextDocument& document) : project_(project), document_(document) {}

    [[nodiscard]] QString Html(std::size_t position) {
        const auto& step = project_.steps.at(position);
        QString html = NotShownHtml(project_);
        for (const auto& note : step.notes) {
            html += NoteHtml(note);
        }
        html += QStringLiteral("<p>%1</p>").arg(Escaped(step.text));
        if (const auto added = core::NamesAddedBy(project_.model, step); !added.empty()) {
            html += Heading(Tr("New parts (blue in the picture)"));
            for (const auto& each : added) {
                html += QStringLiteral("<p>%1</p>").arg(Counted(each.count, {each.name}));
            }
        }
        if (const auto hidden = core::HiddenText(project_, position); !hidden.empty()) {
            html += QStringLiteral("<p>%1</p>").arg(Escaped(hidden));
        }
        if (!step.tools.empty()) {
            html += Heading(Tr("Tools"));
            for (const auto& tool : step.tools) {
                html += QStringLiteral("<p>%1 %2</p>").arg(Picture(tool.picture, kToolPicture), Counted(tool.count, {tool.name, tool.setting}));
            }
        }
        if (!step.fasteners.empty()) {
            html += Heading(Tr("Fasteners"));
            for (const auto& each : step.fasteners) {
                html += QStringLiteral("<p>%1</p>").arg(Counted(each.count, {each.name, each.size, each.torque}));
            }
        }
        for (const auto& each : step.attachments) {
            if (each.kind == core::MediaKind::Picture) {
                html += QStringLiteral("<p>%1<br>%2</p>").arg(Picture(each.media, {kSheetTextWidth, kSheetTextWidth}), Escaped(each.caption));
            }
        }
        return html;
    }

private:
    static QString Heading(const QString& text) { return QStringLiteral("<p><b>%1</b></p>").arg(text); }

    QString Picture(const std::string& media, const QSize& within) {
        const auto file = project_.media.find(media);
        const QImage picture = file == project_.media.end() ? QImage() : PictureFrom(file->second, within);
        if (picture.isNull()) {
            return {};
        }
        const QString name = QStringLiteral("picture:%1").arg(++pictures_);
        document_.addResource(QTextDocument::ImageResource, QUrl(name), picture);
        return QStringLiteral("<img src=\"%1\" style=\"vertical-align:middle\">").arg(name);
    }

    const core::Project& project_;
    QTextDocument& document_;
    int pictures_ = 0;
};

} // namespace

QString Counted(int count, const std::vector<std::string>& texts) {
    QStringList shown;
    for (const auto& text : texts) {
        if (!text.empty()) {
            shown << Escaped(text);
        }
    }
    return (count > 1 ? QStringLiteral("%1 x ").arg(count) : QString()) + shown.join(QStringLiteral(", "));
}

QString NotShownHtml(const core::Project& project) {
    const auto text = core::NotShownText(project.model);
    return text.empty() ? QString() : NoteHtml({core::NoteKind::Caution, text});
}

SheetLook SheetLookOf(const core::Look& look) {
    const auto colors = core::PaperColorsOf(look);
    return {QString::fromStdString(look.font), look.textPercent / 100.0, QColor(QString::fromStdString(colors.ink)), QColor(QString::fromStdString(colors.title))};
}

void StyleSheetText(QTextDocument& document, const SheetLook& look, int width) {
    document.setDefaultFont(FontOf(look, document.defaultFont(), kFontPixels));
    document.setDocumentMargin(0);
    document.setTextWidth(width);
}

void WriteStepText(const core::Project& project, std::size_t position, QTextDocument& document) {
    document.setHtml(SheetText(project, document).Html(position));
}

void DrawSheetText(QPainter& painter, const QTextDocument& document, const SheetLook& look, const QRectF& part) {
    painter.save();
    painter.translate(-part.topLeft());
    painter.setClipRect(part);
    QAbstractTextDocumentLayout::PaintContext context;
    context.palette.setColor(QPalette::Text, look.ink); // The dark look of the system would give white text.
    context.clip = part;
    document.documentLayout()->draw(&painter, context);
    painter.restore();
}

int DrawSheetTitle(QPainter& painter, const SheetLook& look, const QString& title, const QString& under) {
    constexpr int kWhole = kSheetWidth - 2 * kSheetMargin;
    QFont font = FontOf(look, painter.font(), kTitlePixels);
    font.setBold(true);
    painter.setPen(look.title);
    painter.setFont(font);
    QRectF used;
    painter.drawText(QRectF(0, 0, kWhole, font.pixelSize() * 20), Qt::TextWordWrap, title, &used);
    font = FontOf(look, font, kFontPixels);
    font.setBold(false);
    painter.setPen(look.ink);
    painter.setFont(font);
    const QFontMetrics metrics(font);
    painter.drawText(QRectF(0, used.height(), kWhole, metrics.height()), Qt::AlignLeft, metrics.elidedText(under, Qt::ElideRight, kWhole));
    return static_cast<int>(std::ceil(used.height())) + metrics.height();
}

QImage MakeStepSheet(const core::Project& project, std::size_t position, const QImage& view, const QString& name) {
    if (position >= project.steps.size()) {
        return {};
    }
    const auto& step = project.steps[position];
    const QImage model = view.isNull() ? view : view.scaledToWidth(kSheetViewWidth, Qt::SmoothTransformation);
    const SheetLook look = SheetLookOf(project.look);
    QTextDocument text;
    StyleSheetText(text, look);
    WriteStepText(project, position, text);

    const QString title = QStringLiteral("%1. %2").arg(position + 1).arg(QString::fromStdString(step.title));
    const auto* phase = project.PhaseOf(step);
    const QString place = phase ? QStringLiteral("%1, %2").arg(name, QString::fromStdString(phase->name)) : name;
    const QString under = Tr("%1, step %2 of %3").arg(place).arg(position + 1).arg(project.steps.size());
    // Drawn once to nowhere, to know how high it is
    QImage nowhere(1, 1, QImage::Format_RGB888);
    QPainter measuring(&nowhere);
    const int top = 2 * kSheetMargin + DrawSheetTitle(measuring, look, title, under);
    measuring.end();

    QImage sheet(kSheetWidth, top + std::max(model.height(), static_cast<int>(std::ceil(text.size().height()))) + kSheetMargin, QImage::Format_RGB888);
    sheet.fill(Qt::white);
    QPainter painter(&sheet);
    painter.translate(kSheetMargin, kSheetMargin);
    DrawSheetTitle(painter, look, title, under);
    painter.translate(0, top - kSheetMargin);
    painter.drawImage(0, 0, model);
    painter.translate(kSheetMargin + kSheetViewWidth, 0);
    DrawSheetText(painter, text, look, QRectF(QPointF(0, 0), text.size()));
    return sheet;
}

} // namespace instructor::desktop
