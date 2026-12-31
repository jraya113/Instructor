#include "instructor/publish/publish.hpp"

#include "instructor/core/fixtures.hpp"
#include "instructor/core/project_file.hpp"
#include "instructor/core/step_sight.hpp"
#include "instructor/media/media_type.hpp"
#include "meshes.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <exception>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>

namespace instructor::publish {

namespace {

using nlohmann::json;
using Out = core::Result<Published>;
namespace fs = std::filesystem;

constexpr int kVersion = 1; // Of instruction.js. The viewer refuses newer ones.
constexpr std::string_view kPage = "index.html";
constexpr std::string_view kStyle = "viewer.css";
constexpr std::string_view kScript = "viewer.js";
constexpr std::string_view kModel = "model.js";
constexpr std::string_view kInstruction = "instruction.js"; // Also tells that a folder was published by us

struct WebType {
    std::string_view ending;
    std::string_view name;
    bool isCommon; // Nearly all browsers show it.
};
constexpr std::array kWebTypes{
    WebType{".png", "image/png", true},   WebType{".jpg", "image/jpeg", true},       WebType{".mp4", "video/mp4", true},
    WebType{".webm", "video/webm", true}, WebType{".mov", "video/quicktime", false}, WebType{".mkv", "video/x-matroska", false},
    WebType{".avi", "video/x-msvideo", false}, WebType{".wmv", "video/x-ms-wmv", false}, WebType{".wav", "audio/wav", true},
    WebType{".mp3", "audio/mpeg", true},  WebType{".m4a", "audio/mp4", true},        WebType{".aac", "audio/aac", true},
    WebType{".flac", "audio/flac", true}, WebType{".ogg", "audio/ogg", false},
};

const WebType* WebTypeOf(std::string_view bytes) {
    const auto type = media::TypeOf(bytes);
    const auto found = type ? std::ranges::find(kWebTypes, type->ending, &WebType::ending) : kWebTypes.end();
    return found == kWebTypes.end() ? nullptr : &*found;
}

std::set<std::string> UsedMedia(const core::Project& project) {
    std::set<std::string> used;
    for (const auto& step : project.steps) {
        for (const auto& each : step.attachments) {
            if (each.kind != core::MediaKind::Drawing) {
                used.insert(each.media);
            }
        }
        for (const auto& tool : step.tools) {
            used.insert(tool.picture);
        }
    }
    std::erase_if(used, [&](const auto& name) { return !project.media.contains(name); });
    return used;
}

/// A "</script>" in a text would end the script of a page that has everything in one file.
std::string ForScript(std::string text) {
    for (std::size_t at = 0; (at = text.find('<', at)) != std::string::npos;) {
        text.replace(at, 1, "\\u003c");
    }
    return text;
}

std::string ModelScript(const WebModel& model) {
    return "var instructionModel = " + (model.isEmpty ? std::string("null") : ForScript(model.json)) + ";\n";
}

/// What viewer.js puts into the style of the page, which has the standard look
json LookOf(const core::Look& look) {
    const auto colors = core::ColorsOf(look);
    return {{"font", look.font},
            {"textPercent", look.textPercent},
            {"colors",
             {{"page", colors.page},
              {"panel", colors.panel},
              {"ink", colors.ink},
              {"quiet", colors.quiet},
              {"accent", colors.accent},
              {"accent-ink", colors.accentInk},
              {"emphasis", colors.emphasis},
              {"line", colors.line}}}};
}

/// The script with the steps. `source` gives where the page finds a file, from its name in the folder and its bytes.
template <typename Source>
std::string InstructionScript(const core::Project& project, const Pictures& pictures, const Source& source) {
    json out{{"version", kVersion}, {"title", pictures.name.empty() ? project.title : pictures.name}, {"steps", json::parse(core::StepsToJson(project.steps))}};
    if (project.look != core::Look()) {
        out["look"] = LookOf(project.look);
    }
    if (const auto notShown = core::NotShownText(project.model); !notShown.empty()) {
        out["notShown"] = notShown;
    }
    if (const auto fixtures = core::FixtureNames(project.model); !fixtures.empty()) {
        out["fixtures"] = fixtures;
    }
    for (const auto& station : project.stations) { // Only there when the work is divided
        json places = json::array();
        for (const auto& place : station.places) {
            places.push_back({{"id", place.id}, {"name", place.name}});
        }
        out["stations"].push_back({{"id", station.id}, {"name", station.name}, {"places", places}});
    }
    for (const auto& phase : project.phases) { // Only there when the steps are grouped
        out["phases"].push_back({{"id", phase.id}, {"name", phase.name}});
    }
    const auto& views = pictures.views;
    for (std::size_t i = 0; i < project.steps.size() && i < views.size(); ++i) {
        if (!views[i].empty()) {
            out["steps"][i]["view"] = source("views/" + std::to_string(i + 1) + ".png", views[i]);
        }
    }
    for (std::size_t i = 0; i < project.steps.size(); ++i) {
        if (const auto hidden = core::HiddenText(project, i); !hidden.empty()) {
            out["steps"][i]["hiddenText"] = hidden;
        }
    }
    out["media"] = json::object();
    for (const auto& name : UsedMedia(project)) {
        out["media"][name] = source("media/" + name, project.media.at(name));
    }
    out["drawings"] = json::object();
    for (const auto& [name, pages] : pictures.drawings) {
        for (const auto& [page, bytes] : pages) {
            const std::string number = std::to_string(page);
            out["drawings"][name][number] = source("drawings/" + name + "." + number + ".png", bytes);
        }
    }
    return "var instruction = " + ForScript(out.dump(1)) + ";\n";
}

void Replace(std::string& text, std::string_view old, std::string_view by) {
    const auto at = text.find(old);
    if (at == std::string::npos) {
        throw std::runtime_error("The page of the viewer has no " + std::string(old));
    }
    text.replace(at, old.size(), by);
}

void Write(const fs::path& path, std::string_view bytes) {
    std::ofstream file(path, std::ios::binary);
    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    file.close();
    if (!file) {
        throw std::runtime_error("The disk may be full, or nothing may be written there.");
    }
}

/// The same place, with something added to the name.
fs::path Beside(const fs::path& path, const char* added) {
    fs::path beside = path;
    beside += added;
    return beside;
}

Out Failed(const std::exception& why) {
    // The text of a file error is for programmers, and can be in another encoding.
    const bool isFile = dynamic_cast<const fs::filesystem_error*>(&why) != nullptr;
    return Out::Failure(std::string("The instruction cannot be published. ") +
                        (isFile ? "It may be open in another program, or nothing may be written there." : why.what()));
}

} // namespace

core::Result<Published> PublishFolder(const core::Project& project, const Pictures& pictures, const ViewerFiles& viewer,
                                      const fs::path& folder, std::size_t mostTriangles) {
    const fs::path fresh = Beside(folder, ".new");
    const fs::path old = Beside(folder, ".old");
    try {
        const bool isThere = fs::exists(folder);
        if (isThere && !(fs::is_directory(folder) && (fs::is_empty(folder) || fs::exists(folder / kInstruction)))) {
            return Out::Failure("This folder has other files in it. Choose an empty or a new folder.");
        }
        if (fs::exists(fresh) || fs::exists(old)) {
            return Out::Failure("Beside this folder is one that ends with .new or .old. Move it away first, or choose another name.");
        }
        // Everything is written beside it first, so that a failure leaves the published folder as it was.
        fs::create_directories(fresh / "media");
        fs::create_directories(fresh / "views");
        fs::create_directories(fresh / "drawings");
        const auto script = InstructionScript(project, pictures, [&](const std::string& name, const std::string& bytes) {
            Write(fresh / name, bytes);
            return name;
        });
        Write(fresh / kInstruction, script);
        const auto model = MeshesOf(project, mostTriangles);
        Write(fresh / kModel, ModelScript(model));
        Write(fresh / kStyle, viewer.style);
        Write(fresh / kScript, viewer.script);
        Write(fresh / kPage, viewer.page);
        if (isThere) {
            fs::rename(folder, old);
        }
        try {
            fs::rename(fresh, folder);
        } catch (const fs::filesystem_error&) {
            if (isThere) {
                fs::rename(old, folder);
            }
            throw;
        }
        std::error_code ignored; // The new one is in place already.
        fs::remove_all(old, ignored);
        return Out::Success({model.isSimplified});
    } catch (const std::exception& why) {
        std::error_code ignored;
        fs::remove_all(fresh, ignored);
        return Failed(why);
    }
}

core::Result<Published> PublishFile(const core::Project& project, const Pictures& pictures, const ViewerFiles& viewer,
                                    const fs::path& file, std::size_t mostTriangles) {
    const fs::path fresh = Beside(file, ".new");
    try {
        const auto script = InstructionScript(project, pictures, [](const std::string&, const std::string& bytes) {
            const auto* type = WebTypeOf(bytes);
            return "data:" + std::string(type ? type->name : "application/octet-stream") + ";base64," + Base64(bytes);
        });
        const auto model = MeshesOf(project, mostTriangles);
        std::string page = viewer.page;
        Replace(page, R"(<link rel="stylesheet" href="viewer.css">)", "<style>\n" + viewer.style + "</style>");
        Replace(page, R"(<script src="viewer.js"></script>)", "<script>\n" + viewer.script + "</script>");
        Replace(page, R"(<script src="instruction.js"></script>)", "<script>\n" + script + "</script>");
        Replace(page, R"(<script src="model.js"></script>)", "<script>\n" + ModelScript(model) + "</script>");
        Write(fresh, page);
        fs::rename(fresh, file);
        return Out::Success({model.isSimplified});
    } catch (const std::exception& why) {
        std::error_code ignored;
        fs::remove(fresh, ignored);
        return Failed(why);
    }
}

std::vector<std::string> ClipsForFewBrowsers(const core::Project& project) {
    std::vector<std::string> names;
    for (const auto& name : UsedMedia(project)) {
        const auto& bytes = project.media.at(name);
        const auto* type = WebTypeOf(bytes);
        if (!type || !type->isCommon || media::IsHevc(bytes)) {
            names.push_back(name);
        }
    }
    return names;
}

} // namespace instructor::publish
