#pragma once

#include "instructor/core/project.hpp"

#include <QImage>
#include <QPageSize>
#include <QString>

#include <vector>

namespace instructor::desktop {

struct PdfPages {
    QString name; // Of the instruction, for the first page and the foot of each page
    QPageSize::PageSizeId paper = QPageSize::A4;
};

/// Writes the instruction as a PDF file: what is needed, a page for each step, and then the drawings.
/// `views` has the model in each step, and then the finished product for the first page. Gives what went wrong, or nothing.
[[nodiscard]] QString ExportPdf(const core::Project& project, const std::vector<QImage>& views, const QString& path,
                                const PdfPages& pages);

} // namespace instructor::desktop
