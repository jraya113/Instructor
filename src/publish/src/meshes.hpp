#pragma once

#include "instructor/core/project.hpp"

#include <cstddef>
#include <string>

namespace instructor::publish {

struct WebModel {
    std::string json;           // Described in docs/browser_viewer.md
    std::size_t triangles = 0;  // With every copy of a part
    bool isSimplified = false;  // It had more triangles than allowed.
    bool isEmpty = true;        // There is nothing to draw.
};

/// The parts of the model as triangles that a browser can draw. No exact shapes, only what is seen.
[[nodiscard]] WebModel MeshesOf(const core::Project& project, std::size_t mostTriangles);

[[nodiscard]] std::string Base64(std::string_view bytes);

} // namespace instructor::publish
