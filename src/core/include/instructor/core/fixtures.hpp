#pragma once

#include "instructor/core/project.hpp"

#include <cstddef>
#include <set>
#include <string>
#include <string_view>
#include <vector>

// Assembly fixtures hold or guide the product while it is built, and are no part of it. See docs/fixtures.md.
namespace instructor::core {

/// True for a part or assembly that is marked as a fixture, and for everything in one.
[[nodiscard]] bool IsFixture(const Model& model, std::string_view id);

/// The ID in Step::parts with which the step adds this part. Null when it does not add it. No step adds a fixture, also
/// not with an assembly around it.
[[nodiscard]] const std::string* AdderOf(const Model& model, const Step& step, std::string_view part);
[[nodiscard]] bool AddsPart(const Model& model, const Step& step, std::string_view part);
/// The IDs of all parts that the step adds, without assemblies
[[nodiscard]] std::set<std::string> PartsAddedBy(const Model& model, const Step& step);

/// Parts or assemblies with the same name
struct Added {
    std::string name;
    int count = 1;

    friend bool operator==(const Added&, const Added&) = default;
};
/// What a list of the new parts of a step says, in the order of the step. An assembly stands for all in it.
[[nodiscard]] std::vector<Added> NamesAddedBy(const Model& model, const Step& step);

/// Marks a part or assembly as a fixture, and takes it out of the steps. Fixtures in it become a piece of this one.
/// Gives how many steps had it. Nothing happens when the model has no such node, or when it is a fixture already.
std::size_t MarkAsFixture(Project& project, const std::string& id);

/// Makes the fixture that has this ID, or that this node is in, a normal part again. No step adds it then, so it is
/// there from the start until the author puts it into a step.
void UnmarkFixture(Project& project, const std::string& id);

/// The names of the fixtures, in the order of the tree. Each stands for all in it.
[[nodiscard]] std::vector<std::string> FixtureNames(const Model& model);

} // namespace instructor::core
