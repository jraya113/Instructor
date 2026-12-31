#pragma once

#include "instructor/core/model.hpp"

#include <map>
#include <string>

namespace instructor::core {

/// How far each part moves, by its ID, so that all parts can be seen apart. The largest part stays. When the
/// model has fixtures, they stay in its place, and the parts of the product come out of them.
/// Made by the same code as the exploded views of Spark3D.
[[nodiscard]] std::map<std::string, Vec3> FullyExploded(const Model& model);

} // namespace instructor::core
