#pragma once

#include "instructor/core/project.hpp"

#include <optional>
#include <string>
#include <vector>

// Compares the model of an instruction with a newer one from its file. See docs/model_link.md.
namespace instructor::core {

/// What is different in the newer model. The names of the parts, in the order of the tree, each name once.
struct ModelChanges {
    std::vector<std::string> added;
    std::vector<std::string> removed;
    std::vector<std::string> reshaped;
    std::vector<std::string> moved; // Or turned, with the same shape

    [[nodiscard]] bool Any() const { return !added.empty() || !removed.empty() || !reshaped.empty() || !moved.empty(); }
};

/// True when a part is a copy of the other one, which can be moved, turned or mirrored.
[[nodiscard]] bool HaveSameShape(const Shape& a, const Shape& b);

/// True when both are the same body, even if another program made it.
[[nodiscard]] bool IsSameInPlace(const Shape& a, const Shape& b);

/// The parts of a model that come from its file, without the cables that the author drew. The shapes are copies, so
/// another thread can measure them while the model is on the screen. Nothing when there is not enough memory.
[[nodiscard]] std::optional<Model> CopyForComparing(const Project& project);

/// Finds the parts by their IDs. Their names and colors may differ, which is no change for whoever builds.
[[nodiscard]] ModelChanges CompareModels(const Model& before, const Model& now);

/// Puts the newer model into the project. The steps stay, also for parts that are gone, because these can come back with
/// another version. So do the fixtures that are still there, and the cables that the author drew.
void TakeOverModel(Project& project, Model now);

} // namespace instructor::core
