// Writes the pictures of the built-in tools, about one per second. Run it after each change of a design,
// for all tools or only for some kinds:
//
//     instructor_tool_pictures src/tools/pictures [<kind>...]

#include "instructor/tools/tool_library.hpp"
#include "instructor/viewer/model_picture.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

int main(int count, char** arguments) {
    if (count < 2) {
        std::cerr << "Usage: instructor_tool_pictures <folder> [<kind>...]\n";
        return 2;
    }
    const std::filesystem::path folder = arguments[1];
    const std::vector<std::string> wanted(arguments + 2, arguments + count);
    std::filesystem::create_directories(folder);
    for (const auto& kind : instructor::tools::ToolKinds()) {
        if (!wanted.empty() && std::ranges::find(wanted, kind.id) == wanted.end()) {
            continue;
        }
        for (const auto& size : kind.sizes) {
            const auto tool = instructor::tools::MakeTool(kind.id, size);
            const std::string picture = tool ? instructor::viewer::PictureOf(tool.value, 480, 360) : std::string();
            if (picture.empty()) {
                std::cerr << kind.name << ", " << size << ": no picture. " << tool.error << '\n';
                return 1;
            }
            std::ofstream(folder / instructor::tools::PictureFile({kind.id, size}), std::ios::binary) << picture;
        }
    }
    return 0;
}
