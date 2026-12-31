#pragma once

#include "instructor/core/model.hpp"

#include <string>

namespace instructor::viewer {

/// A picture (JPEG) of a whole model on white, made without a window on the screen. A long model lies
/// diagonally, so that it is as large as possible. Empty when nothing can be drawn.
[[nodiscard]] std::string PictureOf(const core::Model& model, int width, int height);

} // namespace instructor::viewer
