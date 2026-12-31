#pragma once

#include "instructor/core/project.hpp"

#include <nlohmann/json_fwd.hpp>

#include <vector>

// How the phases are saved. docs/project_file.md describes it.
namespace instructor::core {

[[nodiscard]] nlohmann::json PhasesToJson(const std::vector<Phase>& phases);
/// Throws an exception when it is damaged.
[[nodiscard]] std::vector<Phase> PhasesFrom(const nlohmann::json& all);

} // namespace instructor::core
