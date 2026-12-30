#include "step_sheet.hpp"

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

constexpr int kWidth = 1920;
constexpr int kMargin = 40;
constexpr int kViewWidth = 1180;
constexpr int kTextWidth = kWidth - kViewWidth - 3 * kMargin;
constexpr int kFontPixels = 24;
constexpr int kTitlePixels = 38;
constexpr QSize kToolPicture{96, 72};
const QColor kInk(0x1c, 0x24, 0x30); // As on the tablet

QString Tr(const char* text) {
    return QCoreApplication::translate("StepSheet", text);
}

QString Escaped(const std::string& text) {
    return QString::fromStdString(text).toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));
}

/// Such as "2 x Hex bit, 5 mm"
QString Counted(int count, const std::vector<std::string>& texts) {
    QStringList shown;
    for (const auto& text : texts) {
        if (!text.empty()) {
            shown << Escaped(text);
        }
    }
    return (count > 1 ? QStringLiteral("%1 x ").arg(count) : QString()) + shown.join(QStringLiteral(", "));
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
    return QStringLiteral("<table width=\"100%\" cellpadding=\"12\" bgcolor=\"%1\"><tr><td><b>%2</b>%3</td></tr></table>").arg(color, before, Escaped(note.text));
}

/// Writes the text of a step as HTML. Its pictures are resources of the document.
class SheetText {
public:
    SheetText(const core::Project& project, QTextDocument& document) : project_(project), document_(document) {}

    [[nodiscard]] QString Html(const core::Step& step) {
        QString html;
        for (const auto& note : step.notes) {
            html += NoteHtml(note);
        }
        html += QStringLiteral("<p>%1</p>").arg(Escaped(step.text));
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
                html += QStringLiteral("<p>%1<br>%2</p>").arg(Picture(each.media, {kTextWidth, kTextWidth}), Escaped(each.caption));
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

QImage MakeStepSheet(const core::Project& project, std::size_t position, const QImage& view) {
    if (position >= project.steps.size()) {
        return {};
    }
    const auto& step = project.steps[position];
    const QImage model = view.isNull() ? view : view.scaledToWidth(kViewWidth, Qt::SmoothTransformation);

    QTextDocument text;
    QFont font = text.defaultFont();
    font.setPixelSize(kFontPixels);
    text.setDefaultFont(font);
    text.setDocumentMargin(0);
    text.setHtml(SheetText(project, text).Html(step));
    text.setTextWidth(kTextWidth);

    QFont titleFont = font;
    titleFont.setPixelSize(kTitlePixels);
    titleFont.setBold(true);
    const QString title = QStringLiteral("%1. %2").arg(position + 1).arg(QString::fromStdString(step.title));
    const QString under = Tr("%1, step %2 of %3").arg(QString::fromStdString(project.title)).arg(position + 1).arg(project.steps.size());
    const int whole = kWidth - 2 * kMargin;
    const int titleHeight = QFontMetrics(titleFont).boundingRect(QRect(0, 0, whole, 10000), Qt::TextWordWrap, title).height();
    const int underHeight = QFontMetrics(font).height();
    const int top = kMargin + titleHeight + underHeight + kMargin;

    QImage sheet(kWidth, top + std::max(model.height(), static_cast<int>(std::ceil(text.size().height()))) + kMargin, QImage::Format_RGB888);
    sheet.fill(Qt::white);
    QPainter painter(&sheet);
    painter.setPen(kInk);
    painter.setFont(titleFont);
    painter.drawText(QRect(kMargin, kMargin, whole, titleHeight), Qt::TextWordWrap, title);
    painter.setFont(font);
    painter.drawText(QRect(kMargin, kMargin + titleHeight, whole, underHeight), Qt::AlignLeft, painter.fontMetrics().elidedText(under, Qt::ElideRight, whole));
    painter.drawImage(kMargin, top, model);
    painter.translate(2 * kMargin + kViewWidth, top);
    QAbstractTextDocumentLayout::PaintContext context;
    context.palette.setColor(QPalette::Text, kInk); // The dark look of the system would give white text.
    text.documentLayout()->draw(&painter, context);
    return sheet;
}

} // namespace instructor::desktop
