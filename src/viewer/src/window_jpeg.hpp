#pragma once

#include <string>

class vtkRenderWindow;

namespace instructor::viewer {

/// What a window that has just been drawn shows, as the bytes of a JPEG file
[[nodiscard]] std::string JpegOf(vtkRenderWindow* window);

} // namespace instructor::viewer
