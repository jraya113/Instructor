#pragma once

#include "instructor/core/model.hpp"
#include "instructor/core/result.hpp"

#include <filesystem>

namespace instructor::cad {

[[nodiscard]] bool IsFbxFile(const std::filesystem::path& path);

/// Reads the triangles of an FBX file with their tree, names and colors, in millimeters and with Z up.
/// The nodes have no IDs yet.
[[nodiscard]] core::Result<core::Model> ReadFbxFile(const std::filesystem::path& path);

} // namespace instructor::cad
