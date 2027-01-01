// Says what Spark Assembler finds in model files. A folder stands for all model files in it.
//
//     instructor_model_info <file or folder>...

#include "instructor/cad/open_model.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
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

/// Such as ", 100 x 60 x 54 mm". To compare two files of the same model.
std::string SizeOf(const instructor::core::Model& model) {
    std::array<double, 3> low{1e99, 1e99, 1e99};
    std::array<double, 3> high{-1e99, -1e99, -1e99};
    for (const auto* part : PartsOf(model)) {
        if (const auto box = spark3d::kernel::KernelAdapter::ComputeBoundingBox(part->shape)) {
            const std::array from{box.value.min.x, box.value.min.y, box.value.min.z};
            const std::array to{box.value.max.x, box.value.max.y, box.value.max.z};
            for (std::size_t i = 0; i < 3; ++i) {
                low[i] = std::min(low[i], from[i]);
                high[i] = std::max(high[i], to[i]);
            }
        }
    }
    std::ostringstream text;
    text << std::fixed << std::setprecision(2) << ", " << high[0] - low[0] << " x " << high[1] - low[1] << " x " << high[2] - low[2] << " mm";
    return text.str();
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
        std::cout << "OK      " << Text(file.filename()) << ": " << PartsOf(model.value).size() << " parts" << SizeOf(model.value) << "\n";
        for (const auto& warning : model.value.warnings) {
            std::cout << "        " << warning << "\n";
        }
    }
    std::cout << files.size() << " files, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
