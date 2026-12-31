#pragma once

#include "instructor/core/model_changes.hpp"

#include <string>

// Finds out whether the file that a model came from has changed since. See docs/model_link.md.
namespace instructor::cad {

enum class ModelState {
    Same,       // No part differs. The file itself can, for example after another revision
    Changed,
    Missing,    // There is no such file.
    NotWhole,   // Parts of it are missing here, so nobody can compare it.
    Unreadable,
};

struct ModelCheck {
    ModelState state = ModelState::Same;
    std::string problem{}; // A sentence for the user when nothing could be compared
    core::ModelChanges changes{};
    core::Model now{};     // As the file has it, when it changed. Its source is up to date
    std::string sha256{};  // Of the file now, when it could be read
};

/// Reads the file that `before.source` names, and compares its parts with those of `before`. Takes as long as opening it.
[[nodiscard]] ModelCheck CheckModel(const core::Model& before);

} // namespace instructor::cad
