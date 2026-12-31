#pragma once

#include "instructor/core/project.hpp"

#include <filesystem>
#include <string>

namespace instructor::core {

/// The name of an instruction for people. That is its title when somebody chose one. A new instruction has the name of
/// its model there, and then the name of the file in which the author saved it says more. `file` is empty for one that
/// is not saved yet.
[[nodiscard]] std::string NameOf(const Project& project, const std::filesystem::path& file);

/// True when `name` can stand for this instruction in a note from an operator: it is the title, or the name of the model,
/// which the title was before somebody chose one.
[[nodiscard]] bool IsNamed(const Project& project, const std::string& name);

} // namespace instructor::core
