#pragma once

#include "instructor/core/model.hpp"
#include "instructor/core/result.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace instructor::cad {

/// The endings of the files that OpenModel reads, in small letters and with the dot.
[[nodiscard]] std::vector<std::string> ModelEndings();

/// Opens a STEP, IGES, BREP or SPARK file. The file is only read. The error is a sentence for the user.
[[nodiscard]] core::Result<core::Model> OpenModel(const std::filesystem::path& path);

} // namespace instructor::cad
