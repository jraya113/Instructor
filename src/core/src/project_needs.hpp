#pragma once

#include "instructor/core/project.hpp"

#include <nlohmann/json_fwd.hpp>

#include <string>
#include <vector>

// What a program must know to open a project. docs/project_file.md describes it.
namespace instructor::core {

/// The words for what this project uses beyond version 1. `linksToOtherDocument`: the file names another model of the
/// model file than the main one.
[[nodiscard]] std::vector<std::string> NeedsOf(const Project& project, bool linksToOtherDocument);
/// False when a newer program wrote a word that this one does not know.
[[nodiscard]] bool KnowsAll(const nlohmann::json& needs);

} // namespace instructor::core
