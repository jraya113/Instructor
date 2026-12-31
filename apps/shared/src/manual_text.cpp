#include "manual_text.hpp"

#include "manual.hpp"

#include <QFontInfo>
#include <QImageReader>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <QTextTable>
#include <QUrl>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace instructor::shared {

namespace {

void FitTables(QTextDocument& document, const QColor& lines) {
    for (auto* frame : document.rootFrame()->childFrames()) {
        if (auto* table = qobject_cast<QTextTable*>(frame)) {
            auto format = table->format();
            format.setCellPadding(6);
            format.setCellSpacing(0);
            format.setBorder(1);
            format.setBorderCollapse(true);
            format.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
            format.setBorderBrush(lines);
            format.setTopMargin(6);
            format.setBottomMargin(12);
            table->setFormat(format);
        }
    }
}

/// Qt works out sizes and distances from points only, and Operator has its font in pixels. So they are set here.
void FitText(QTextDocument& document) {
    constexpr std::array kHeadingSizes{1.9, 1.55, 1.25, 1.1}; // Compared with the text
    const int size = QFontInfo(document.defaultFont()).pixelSize();
    for (auto block = document.begin(); block.isValid(); block = block.next()) {
        QTextCursor cursor(block);
        if (cursor.currentTable()) {
            continue;
        }
        QTextBlockFormat space;
        const int level = block.blockFormat().headingLevel();
        space.setTopMargin(level > 0 && block.blockNumber() > 0 ? 1.4 * size : 0);
        space.setBottomMargin(block.textList() ? 0.3 * size : 0.6 * size);
        cursor.mergeBlockFormat(space);
        if (level > 0) {
            cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            auto format = cursor.charFormat();
            format.clearProperty(QTextFormat::FontSizeAdjustment); // It would win.
            const auto step = std::min(static_cast<std::size_t>(level), kHeadingSizes.size()) - 1;
            format.setProperty(QTextFormat::FontPixelSize, static_cast<int>(std::lround(size * kHeadingSizes[step])));
            cursor.setCharFormat(format);
        }
    }
}

struct Picture {
    int position = 0;
    QTextImageFormat format;
};

std::vector<Picture> PicturesIn(const QTextDocument& document) {
    std::vector<Picture> pictures;
    for (auto block = document.begin(); block.isValid(); block = block.next()) {
        for (auto part = block.begin(); !part.atEnd(); ++part) {
            if (part.fragment().charFormat().isImageFormat()) {
                pictures.push_back({part.fragment().position(), part.fragment().charFormat().toImageFormat()});
            }
        }
    }
    return pictures;
}

void FitPictures(QTextDocument& document, double widest) {
    for (auto& [position, format] : PicturesIn(document)) {
        const QSize size = QImageReader(Manual::Folder() + format.name()).size();
        if (size.isEmpty()) {
            continue; // Then its description is shown.
        }
        // The pictures have twice the size, for sharp screens.
        format.setWidth(std::min(widest, size.width() / 2.0));
        format.setHeight(format.width() * size.height() / size.width());
        QTextCursor cursor(&document);
        cursor.setPosition(position);
        cursor.setPosition(position + 1, QTextCursor::KeepAnchor);
        cursor.setCharFormat(format);
    }
}

} // namespace

void FillManualText(QTextDocument& document, const QString& markdown, double widestPicture, const QColor& lines) {
    document.setBaseUrl(QUrl(QStringLiteral("qrc") + Manual::Folder()));
    document.setMarkdown(markdown);
    FitText(document);
    FitTables(document, lines);
    FitPictures(document, widestPicture);
}

} // namespace instructor::shared
