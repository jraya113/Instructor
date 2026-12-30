// Publishes a project for browsers without Author, so without pictures of the model:
//   instructor_publish_project project.winst build/windows-release/browser_viewer folder
//   instructor_publish_project project.winst build/windows-release/browser_viewer file.html
#include "instructor/core/project_file.hpp"
#include "instructor/publish/publish.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace {

std::string Read(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

} // namespace

int main(int count, char* arguments[]) {
    if (count != 4) {
        std::cerr << "Usage: instructor_publish_project <project> <folder of the viewer> <folder or .html file>\n";
        return 2;
    }
    const auto project = instructor::core::LoadProject(arguments[1]);
    if (!project) {
        std::cerr << project.error << '\n';
        return 1;
    }
    const std::filesystem::path from = arguments[2];
    const std::filesystem::path to = arguments[3];
    const instructor::publish::ViewerFiles viewer{Read(from / "index.html"), Read(from / "viewer.css"), Read(from / "viewer.js")};
    const auto done = to.extension() == ".html" ? instructor::publish::PublishFile(project.value, {}, viewer, to)
                                                : instructor::publish::PublishFolder(project.value, {}, viewer, to);
    if (!done) {
        std::cerr << done.error << '\n';
        return 1;
    }
    return 0;
}
