// Says what Instructor finds in model files. A folder stands for all model files in it.
//
//     instructor_model_info <file or folder>...

#include "instructor/cad/open_model.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;

std::string Text(const fs::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

std::string Lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

bool IsModel(const fs::path& file) {
    const auto endings = instructor::cad::ModelEndings();
    return std::any_of(endings.begin(), endings.end(), [&file](const auto& ending) { return Lower(Text(file.extension())) == Lower(ending); });
}

} // namespace

int main(int argc, char* argv[]) {
    std::vector<fs::path> files;
    for (int i = 1; i < argc; ++i) {
        const fs::path path(argv[i]);
        if (!fs::is_directory(path)) {
            files.push_back(path);
            continue;
        }
        for (const auto& entry : fs::recursive_directory_iterator(path)) {
            if (entry.is_regular_file() && IsModel(entry.path())) {
                files.push_back(entry.path());
            }
        }
    }
    int failed = 0;
    for (const auto& file : files) {
        const auto model = instructor::cad::OpenModel(file);
        if (!model) {
            ++failed;
            std::cout << "FAILED  " << Text(file.filename()) << ": " << model.error << "\n";
            continue;
        }
        std::cout << "OK      " << Text(file.filename()) << ": " << PartsOf(model.value).size() << " parts\n";
        for (const auto& warning : model.value.warnings) {
            std::cout << "        " << warning << "\n";
        }
    }
    std::cout << files.size() << " files, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
