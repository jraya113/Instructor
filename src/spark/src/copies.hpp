#pragma once

#include "instructor/core/model.hpp"

#include <nlohmann/json_fwd.hpp>

#include <string>
#include <vector>

// Copies of a part that a pattern in an assembly makes
namespace instructor::spark {

/// A pattern of a whole part whose copies can all be placed. With copies left out, the file does not say which ones those are.
[[nodiscard]] bool PlacesCopies(const nlohmann::json& feature);

/// Spark3D names copies after their pattern. Here they are called as the part, with the next number, so that a bolt stays a bolt.
[[nodiscard]] std::string NameOfCopy(const std::vector<core::Node>& nodes, const core::Node& original);

} // namespace instructor::spark
