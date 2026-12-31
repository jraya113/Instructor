#include "instructor/core/instruction_name.hpp"

namespace instructor::core {

std::string NameOf(const Project& project, const std::filesystem::path& file) {
    const bool isChosen = !project.title.empty() && project.title != project.model.name;
    if (isChosen || file.empty()) {
        return project.title;
    }
    const auto name = file.stem().u8string();
    return {name.begin(), name.end()};
}

} // namespace instructor::core
