// Writes the picture of every tool in the built-in library. Run it after each change of a design:
//
//     instructor_tool_pictures src/tools/pictures

#include "instructor/tools/tool_library.hpp"
#include "instructor/viewer/model_picture.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

int main(int count, char** arguments) {
    if (count != 2) {
        std::cerr << "Usage: instructor_tool_pictures <folder>\n";
        return 2;
    }
    const std::filesystem::path folder = arguments[1];
    std::filesystem::create_directories(folder);
    for (const auto& kind : instructor::tools::ToolKinds()) {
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
