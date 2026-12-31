#pragma once

#include "instructor/core/result.hpp"

#include <filesystem>
#include <string>

namespace instructor::drawings {

struct DxfDrawing {
    std::string svg; // Black lines on nothing. Qt and every browser show it
    int leftOut = 0; // How many texts, dimensions and other things of the file are not in it
};

/// Turns the lines of a DXF file into an SVG picture, because no viewer of ours reads DXF.
[[nodiscard]] core::Result<DxfDrawing> ReadDxf(const std::filesystem::path& file);

} // namespace instructor::drawings
