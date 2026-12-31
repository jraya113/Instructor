#pragma once

#include "instructor/core/project.hpp"

#include <filesystem>
#include <string>

namespace instructor::core {

/// The name of an instruction for people. That is its title when somebody chose one. A new instruction has the name of
/// its model there, and then the name of the file in which the author saved it says more. `file` is empty for one that
/// is not saved yet.
[[nodiscard]] std::string NameOf(const Project& project, const std::filesystem::path& file);

} // namespace instructor::core
