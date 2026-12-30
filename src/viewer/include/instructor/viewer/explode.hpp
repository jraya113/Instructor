#pragma once

#include "instructor/core/model.hpp"

#include <map>
#include <string>

namespace instructor::viewer {

/// How far each part moves, by its ID, so that all parts can be seen apart. The largest part stays.
/// Made by the same code as the exploded views of Spark3D.
[[nodiscard]] std::map<std::string, core::Vec3> FullyExploded(const core::Model& model);

} // namespace instructor::viewer
