#pragma once

#include "instructor/core/result.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace instructor::cad {

/// The endings of the files of other CAD programs that cadmpeg turns into STEP, in small letters and with the dot
[[nodiscard]] const std::vector<std::string>& NativeEndings();

/// True for the files of other CAD programs, also for those that can only be opened as STEP
[[nodiscard]] bool IsNativeFile(const std::filesystem::path& path);

struct ConvertedFile {
    std::filesystem::path step;
    std::vector<std::string> warnings; // Sentences for the user, such as about missing parts
};

/// Turns a file of Alibre or Inventor into a STEP file in `folder`, with the program cadmpeg beside the app.
/// The parts of an Alibre assembly are found in its folder.
[[nodiscard]] core::Result<ConvertedFile> ConvertToStep(const std::filesystem::path& path, const std::filesystem::path& folder);

/// What cadmpeg's report says about parts that were not found, as a sentence for the user. Empty when it has all parts.
[[nodiscard]] std::string MissingParts(const std::string& report);

} // namespace instructor::cad
