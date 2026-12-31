#include "instructor/spark/spark_model.hpp"

#include "documents.hpp"
#include "spark3d/package/documents.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>

namespace instructor::spark {

namespace {

using nlohmann::json;
namespace package = spark3d::package;

/// What a document places, in the order of its features
struct Places {
    std::vector<std::string> inFile; // Documents of the same file
    std::size_t others = 0;          // Parts in other files, standard parts, and copies that a pattern makes
};

Places PlacesOf(const std::filesystem::path& path, const std::string& inside) {
    Places places;
    try {
        const auto document = OpenDocument({path, inside, nullptr});
        for (const auto& feature : document.text.value("features", json::array())) {
            if (feature.value("suppressed", false) || feature.value("rolledBack", false)) {
                continue;
            }
            const auto link = feature.value("type", std::string()) == "Component" ? feature.value("component", std::string()) : std::string();
            if (link.starts_with('#')) {
                places.inFile.push_back(link.substr(1));
            } else {
                places.others += link.empty() ? feature.value("frames", json::array()).size() : 1;
            }
        }
    } catch (const ReadError&) { // It is said when somebody opens this document.
    } catch (const json::exception&) {
    }
    return places;
}

/// About how many parts an assembly has, with those of the assemblies in it
std::size_t CountParts(const std::map<std::string, Places>& all, const std::string& inside, std::size_t depth = 0) {
    const auto found = all.find(inside);
    constexpr std::size_t kDeepest = 8;
    if (found == all.end() || depth == kDeepest || (found->second.inFile.empty() && found->second.others == 0)) {
        return 1;
    }
    std::size_t count = found->second.others;
    for (const auto& each : found->second.inFile) {
        count += CountParts(all, each, depth + 1);
    }
    return count;
}

} // namespace

std::vector<core::ModelInFile> ModelsIn(const std::filesystem::path& path) {
    const auto documents = package::DocumentsIn(path);
    const auto isModel = [](const package::DocumentInFile& each) { return each.kind == package::Kind::Part || each.kind == package::Kind::Assembly; };
    if (documents.empty() || !isModel(documents.front())) {
        return {};
    }
    std::map<std::string, Places> places;
    std::set<std::string> placed;
    for (const auto& each : documents) {
        if (each.kind == package::Kind::Assembly) {
            const auto& known = places[each.inside] = PlacesOf(path, each.inside);
            placed.insert(known.inFile.begin(), known.inFile.end());
        }
    }
    std::vector<std::pair<std::size_t, core::ModelInFile>> found;
    for (const auto& each : documents) {
        const bool isAssembly = each.kind == package::Kind::Assembly;
        if (each.inside.empty() || (isAssembly && !placed.contains(each.inside))) {
            found.emplace_back(isAssembly ? CountParts(places, each.inside) : 0, core::ModelInFile{each.inside, each.name.empty() ? Utf8(path.stem()) : each.name, isAssembly});
        }
    }
    std::ranges::stable_sort(found, std::ranges::greater(), [](const auto& each) { return each.first; });
    std::vector<core::ModelInFile> models;
    for (auto& [count, model] : found) {
        models.push_back(std::move(model));
    }
    return models;
}

} // namespace instructor::spark
