#pragma once

#include "instructor/core/project.hpp"
#include "instructor/core/result.hpp"

#include <filesystem>
#include <string>
#include <vector>

// Writes a project so that a web browser can show it, see docs/browser_viewer.md.
namespace instructor::publish {

/// The contents of the files in apps/browser/viewer. They are the same for every instruction.
struct ViewerFiles {
    std::string page;   // index.html
    std::string style;  // viewer.css
    std::string script; // viewer.js
};

/// Writes a folder with `index.html`, the steps and the media files. `views` has a PNG picture of the model for each step,
/// or is empty. Replaces a folder that was published before, but no other folder that has something in it.
[[nodiscard]] core::Result<bool> PublishFolder(const core::Project& project, const std::vector<std::string>& views, const ViewerFiles& viewer,
                                               const std::filesystem::path& folder);

/// Writes the same as one file with everything in it.
[[nodiscard]] core::Result<bool> PublishFile(const core::Project& project, const std::vector<std::string>& views, const ViewerFiles& viewer,
                                             const std::filesystem::path& file);

/// The names of the media files of the steps that many browsers cannot play.
[[nodiscard]] std::vector<std::string> ClipsForFewBrowsers(const core::Project& project);

} // namespace instructor::publish
