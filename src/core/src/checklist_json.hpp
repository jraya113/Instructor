#pragma once

#include "instructor/core/checklist.hpp"

#include <nlohmann/json.hpp>

// The JSON of checklists, for project files too. Reading throws when something is missing or has an unknown name.
namespace instructor::core {

[[nodiscard]] nlohmann::json QuestionToJson(const Question& question);
[[nodiscard]] Question QuestionFrom(const nlohmann::json& j);
[[nodiscard]] nlohmann::json ChecklistToJson(const Checklist& checklist);
[[nodiscard]] Checklist ChecklistFrom(const nlohmann::json& j);

} // namespace instructor::core
