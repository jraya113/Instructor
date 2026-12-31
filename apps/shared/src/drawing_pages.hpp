#pragma once

#include <QByteArray>
#include <QImage>
#include <QSizeF>

#include <memory>
#include <string>

namespace instructor::shared {

/// The pages of a drawing: a PDF file, or an SVG or other picture, which has one page. Use it in one thread only.
class DrawingPages {
public:
    explicit DrawingPages(const std::string& bytes);
    ~DrawingPages();
    DrawingPages(const DrawingPages&) = delete;
    DrawingPages& operator=(const DrawingPages&) = delete;

    /// 0 when it cannot be shown, because it is damaged or needs a password
    [[nodiscard]] int Count() const;
    /// The shape of a page, counted from 1. Its unit differs between the kinds of files.
    [[nodiscard]] QSizeF Size(int page) const;
    /// On white, with this many pixels on the longer side. Null when there is no such page.
    [[nodiscard]] QImage Render(int page, int longerSide) const;

private:
    struct File;
    std::unique_ptr<File> file_;
};

} // namespace instructor::shared
