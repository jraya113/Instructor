#pragma once

#include "instructor/assistant/cad_programs.hpp"

// Alibre Design and Autodesk Inventor, which other programs on Windows can control
namespace instructor::assistant {

[[nodiscard]] core::Result<OpenModel> FetchByAutomation(CadProgram program, const std::filesystem::path& folder);
[[nodiscard]] std::string WhyNotAutomated(CadProgram program);

} // namespace instructor::assistant
