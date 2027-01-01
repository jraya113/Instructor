#pragma once

#include "instructor/core/checklist.hpp"

#include <string>
#include <vector>

namespace instructor::checklists {

/// The checklists that come with Spark Assembler, one for each moment. Their IDs start with "standard-" and stay the same.
[[nodiscard]] const std::vector<core::Checklist>& StandardChecklists();

/// A copy that the shop can change. It never changes when Spark Assembler's own checklist does.
[[nodiscard]] core::Checklist CopyOf(const core::Checklist& checklist, std::string id, std::string title);

} // namespace instructor::checklists
