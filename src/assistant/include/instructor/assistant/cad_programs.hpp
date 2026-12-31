#pragma once

#include "instructor/core/result.hpp"

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace instructor::assistant {

enum class CadProgram { Spark3D, Alibre, Inventor };

[[nodiscard]] std::string NameOf(CadProgram program);

/// What is open in a CAD program
struct OpenModel {
    CadProgram program = CadProgram::Spark3D;
    std::string name;           // Of the document, for people
    std::filesystem::path file; // To read. It is the document itself, or a STEP file that the CAD program has just written
    std::string remark{};       // What the person should know about it, such as that changes are not in it
};

/// Gets the model that is shown in this CAD program, which must be running. Alibre and Inventor write it as a STEP file
/// into `folder`, which must exist. Nothing changes in the CAD program. It can take minutes, so do not call it on the
/// thread of a window. The error is a sentence that says what to do.
[[nodiscard]] core::Result<OpenModel> FetchFrom(CadProgram program, const std::filesystem::path& folder);

/// The same, from the only CAD program that has a model open. Says which ones when there are several.
[[nodiscard]] core::Result<OpenModel> FetchFromAny(const std::filesystem::path& folder);

/// Reads the answer of Spark3D's tool list_documents. Here for the tests
[[nodiscard]] core::Result<OpenModel> ShownInSpark3D(const std::string& answer);

/// Whether these programs run and have a model open. An empty text means yes, and any other says why not.
[[nodiscard]] std::string WhyNotReady(CadProgram program);

} // namespace instructor::assistant
