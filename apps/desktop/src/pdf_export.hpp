#pragma once

#include "instructor/core/project.hpp"

#include <QImage>
#include <QString>

#include <vector>

namespace instructor::desktop {

/// Writes the instruction as a PDF file for A4 paper: what is needed, a page for each step, and then the drawings.
/// `views` has the model in each step, and then the finished product for the first page. Gives what went wrong, or nothing.
[[nodiscard]] QString ExportPdf(const core::Project& project, const std::vector<QImage>& views, const QString& path);

} // namespace instructor::desktop
