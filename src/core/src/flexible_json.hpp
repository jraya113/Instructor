#pragma once

#include "instructor/core/flexible.hpp"

#include <nlohmann/json.hpp>

// The JSON of flexible parts in project files. Reading throws when something is missing or makes no sense.
namespace instructor::core {

[[nodiscard]] nlohmann::json FlexiblePartToJson(const FlexiblePart& part);
[[nodiscard]] FlexiblePart FlexiblePartFrom(const nlohmann::json& j);
[[nodiscard]] nlohmann::json PartShapeToJson(const PartShape& shape);
[[nodiscard]] PartShape PartShapeFrom(const nlohmann::json& j);

} // namespace instructor::core
