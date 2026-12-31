#pragma once

#include "instructor/core/model.hpp"

#include <nlohmann/json_fwd.hpp>

#include <map>
#include <string>
#include <vector>

// Copies of a part that a pattern in an assembly makes
namespace instructor::spark {

/// A pattern of a whole part whose copies can all be placed. With copies left out, the file does not say which ones those are.
[[nodiscard]] bool PlacesCopies(const nlohmann::json& feature);

/// Spark3D names copies after their pattern. Here they are called as the part, with the next number, so that a bolt stays a bolt.
[[nodiscard]] std::string NameOfCopy(const std::vector<core::Node>& nodes, const core::Node& original);

/// True when Spark3D named the body `id` after its part, such as "Bolt:2". Older versions called it after the pattern or
/// the mirror that made it.
[[nodiscard]] bool IsNamedAfterPart(const nlohmann::json& features, const std::string& id, const std::string& name);

/// Bodies that a mirror in the assembly made have the name of that feature. Gives them the name of their original, such as
/// "Bracket (mirrored)", unless the user has `chosen` one, by the ID of the body.
void NameMirrored(const nlohmann::json& features, const std::map<std::string, std::string>& chosen, std::vector<core::Node>& nodes);

} // namespace instructor::spark
