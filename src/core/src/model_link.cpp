#include "instructor/core/model_link.hpp"

#include "model_link_json.hpp"
#include "spark3d/package/linked_file.hpp"
#include "spark3d/package/package.hpp"
#include "spark3d/package/sha256.hpp"
#include "spark3d/process/program_search.hpp"

#include <fstream>
#include <iterator>
#include <system_error>

namespace instructor::core {

namespace {

using nlohmann::json;
namespace fs = std::filesystem;
namespace package = spark3d::package;

constexpr const char* kPath = "path";
constexpr const char* kSha256 = "sha256";

std::string Utf8(const fs::path& path) {
    const auto text = path.generic_u8string();
    return {text.begin(), text.end()};
}

/// The same name for the same file, however the user came to it
fs::path Whole(const fs::path& path) {
    std::error_code failed;
    auto whole = fs::weakly_canonical(fs::absolute(path, failed), failed);
    return failed ? path.lexically_normal() : whole;
}

bool IsInside(const fs::path& path, const fs::path& folder) {
    const auto relative = path.lexically_relative(folder);
    return !relative.empty() && *relative.begin() != "..";
}

std::string TextIn(const json& object, const char* name) {
    const auto found = object.is_object() ? object.find(name) : object.end();
    return found != object.end() && found->is_string() ? found->get<std::string>() : std::string();
}

} // namespace

fs::path HomeFolder() {
#ifdef _WIN32
    return spark3d::process::Environment(L"USERPROFILE");
#else
    return spark3d::process::Environment("HOME");
#endif
}

std::optional<std::string> PathToModel(const fs::path& model, const fs::path& project, const fs::path& home) {
    if (model.empty()) {
        return std::nullopt;
    }
    const auto file = Whole(model);
    const auto folder = Whole(project).parent_path();
    const auto path = file.lexically_relative(folder);
    if (path.empty() || path == "." || path.is_absolute()) {
        return std::nullopt; // Another drive
    }
    const auto own = home.empty() ? home : Whole(home);
    if (!own.empty() && IsInside(file, own) && !IsInside(folder, own)) {
        return std::nullopt;
    }
    return Utf8(path);
}

std::optional<fs::path> ModelAt(const std::string& path, const fs::path& project) {
    const fs::path relative(std::u8string(path.begin(), path.end()));
    // Windows would sign in to another computer by itself, which a file from someone else must not cause.
    if (path.empty() || relative.has_root_path() || !package::ServerOf(path).empty()) {
        return std::nullopt;
    }
    std::error_code failed;
    const auto from = fs::absolute(project, failed);
    return ((failed ? project : from).parent_path() / relative).lexically_normal();
}

std::string Sha256Of(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(in), {}};
    return in.bad() || bytes.empty() ? std::string() : package::Sha256(bytes);
}

json SourceToJson(const std::optional<ModelSource>& source, const fs::path& project) {
    const auto path = source ? PathToModel(source->file, project) : std::nullopt;
    if (!path) {
        return {};
    }
    json j{{kPath, *path}};
    if (!source->sha256.empty()) {
        j[kSha256] = source->sha256;
    }
    return j;
}

std::optional<ModelSource> SourceFrom(const json& j, const fs::path& project) {
    const auto file = ModelAt(TextIn(j, kPath), project);
    return file ? std::optional(ModelSource{*file, TextIn(j, kSha256)}) : std::nullopt;
}

std::optional<ProjectMark> MarkOf(const fs::path& project) {
    const auto file = package::Reader::OpenFile(project);
    const auto text = file ? file->Read(kProjectEntry) : std::nullopt;
    json j = text && !package::IsTooDeep(*text) ? json::parse(*text, nullptr, false) : json();
    if (!j.is_object()) {
        return std::nullopt;
    }
    ProjectMark mark;
    if (const auto model = j.find("model"); model != j.end() && model->is_object() && model->contains("source")) {
        auto& source = model->at("source");
        mark.source = SourceFrom(source, project);
        if (source.is_object()) {
            source.erase(kPath);
        }
    }
    std::string all = j.dump(-1, ' ', false, json::error_handler_t::replace);
    for (const auto& name : file->Names()) {
        if (name != kProjectEntry) {
            all += "\n" + name + " " + file->ContentMark(name);
        }
    }
    mark.content = package::Sha256(all);
    return mark;
}

} // namespace instructor::core
