#pragma once

#include "instructor/core/project.hpp"
#include "instructor/core/result.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

// Writes a project so that a web browser can show it, see docs/browser_viewer.md.
namespace instructor::publish {

/// How many triangles a browser gets at most. An estimate, until it is measured on real devices.
inline constexpr std::size_t kMostTriangles = 1000000;

struct Published {
    bool isSimplified = false; // The model had more triangles, so some got larger ones.
};

/// The contents of the files that cmake/BrowserViewer.cmake makes. They are the same for every instruction.
struct ViewerFiles {
    std::string page;   // index.html
    std::string style;  // viewer.css
    std::string script; // viewer.js
};

/// Writes a folder with `index.html`, the steps, the model and the media files. `views` has a PNG picture of the model for each step,
/// or is empty. Replaces a folder that was published before, but no other folder that has something in it.
[[nodiscard]] core::Result<Published> PublishFolder(const core::Project& project, const std::vector<std::string>& views, const ViewerFiles& viewer,
                                                    const std::filesystem::path& folder, std::size_t mostTriangles = kMostTriangles);

/// Writes the same as one file with everything in it.
[[nodiscard]] core::Result<Published> PublishFile(const core::Project& project, const std::vector<std::string>& views, const ViewerFiles& viewer,
                                                  const std::filesystem::path& file, std::size_t mostTriangles = kMostTriangles);

/// The names of the media files of the steps that many browsers cannot play.
[[nodiscard]] std::vector<std::string> ClipsForFewBrowsers(const core::Project& project);

} // namespace instructor::publish
