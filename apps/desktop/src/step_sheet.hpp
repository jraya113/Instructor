#pragma once

#include "instructor/core/project.hpp"

#include <QImage>

#include <cstddef>

namespace instructor::desktop {

/// A picture of a whole step, for a print or an e-mail: `view` with the model on the left, and on the right what to do,
/// what is needed, and the pictures of the step. It is as high as the text needs.
[[nodiscard]] QImage MakeStepSheet(const core::Project& project, std::size_t position, const QImage& view);

} // namespace instructor::desktop
