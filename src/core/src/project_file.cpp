#include "instructor/core/project_file.hpp"

#include "checklist_json.hpp"
#include "flexible_json.hpp"
#include "model_link_json.hpp"
#include "phase_json.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/package/package.hpp"
#include "spark3d/package/safe_file.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace instructor::core {

namespace {

using nlohmann::json;
using spark3d::kernel::KernelAdapter;
namespace package = spark3d::package;

constexpr const char* kFormat = "Instructor project";
constexpr std::string_view kMediaFolder = "media/";
// What a project can need from version 2 on. A program that does not know a word would lose that when it saves.
constexpr const char* kStations = "stations";
constexpr const char* kChecklists = "checklists";
constexpr const char* kShiftChecklists = "shiftChecklists";
constexpr const char* kFlexible = "flexible";
constexpr const char* kDrawnCables = "drawn-cables";
constexpr const char* kPlugs = "plugs";
constexpr const char* kConnectors = "connectors";
constexpr const char* kStretching = "stretching";
constexpr const char* kNotShown = "not-shown"; // An older program would show the model as if it were whole.
constexpr const char* kFixtures = "fixtures";  // An older program would lose which parts are no part of the product.
constexpr const char* kHiddenInStep = "hidden-in-step"; // An older program would cover the work with these parts.
constexpr const char* kSeeThrough = "see-through";     // The same
constexpr const char* kPhases = "phases";
constexpr std::array kKnownNeeds{kStations,   kChecklists, kFlexible, kDrawnCables,  kPlugs,      kConnectors,
                                 kStretching, kNotShown,   kFixtures, kHiddenInStep, kSeeThrough, kPhases};
// Not among the needs: a program that does not know it shows the same steps in the standard look.
constexpr const char* kLook = "look";
// Not among the needs either: without the link, the instruction itself is still whole.
constexpr const char* kSource = "source";
constexpr const char* kChosenNames = "chosenNames"; // The same, because the nodes have these names already
constexpr const char* kSourceDocument = "sourceDocument"; // The same

// These names are in saved files. Add new ones, but never change one.
constexpr std::array kNoteKinds{std::pair{NoteKind::Info, "info"}, std::pair{NoteKind::Caution, "caution"},
                                std::pair{NoteKind::Warning, "warning"}, std::pair{NoteKind::Check, "check"}};
constexpr std::array kMediaKinds{std::pair{MediaKind::Picture, "picture"}, std::pair{MediaKind::Video, "video"},
                                 std::pair{MediaKind::Audio, "audio"}, std::pair{MediaKind::Drawing, "drawing"}};

template <typename Kinds, typename Kind>
const char* NameOf(const Kinds& kinds, Kind kind) {
    for (const auto& [value, name] : kinds) {
        if (value == kind) {
            return name;
        }
    }
    throw std::logic_error("A kind has no name");
}

template <typename Kinds>
auto KindFrom(const Kinds& kinds, const std::string& text) {
    for (const auto& [value, name] : kinds) {
        if (text == name) {
            return value;
        }
    }
    throw std::runtime_error("Unknown kind: " + text);
}

std::string Utf8(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

/// Puts the shapes into entries of their own, and gives the tree that names them.
json ToJson(const std::vector<Node>& nodes, std::vector<package::Entry>& entries) {
    json out = json::array();
    for (const auto& node : nodes) {
        json j{{"id", node.id}, {"name", node.name}};
        if (node.color) {
            j["color"] = {node.color->r, node.color->g, node.color->b};
        }
        if (!node.shape.IsNull()) {
            auto brep = KernelAdapter::SerializeBrepWithoutDisplay(node.shape);
            if (!brep) {
                throw std::runtime_error("The shape of " + node.name + " cannot be saved. " + brep.error);
            }
            const std::string name = "model/" + std::to_string(entries.size() + 1) + ".brep";
            entries.push_back({name, std::move(brep.value), 0});
            j["shape"] = name;
        }
        if (!node.children.empty()) {
            j["children"] = ToJson(node.children, entries);
        }
        out.push_back(std::move(j));
    }
    return out;
}

std::vector<Node> NodesFrom(const json& all, const package::Reader& file) {
    std::vector<Node> nodes;
    for (const auto& j : all) {
        Node node;
        node.id = j.at("id").get<std::string>();
        node.name = j.at("name").get<std::string>();
        if (const auto color = j.find("color"); color != j.end()) {
            node.color = Color{color->at(0).get<double>(), color->at(1).get<double>(), color->at(2).get<double>()};
        }
        if (const auto name = j.find("shape"); name != j.end()) {
            const auto brep = file.Read(name->get<std::string>());
            auto shape = brep ? KernelAdapter::DeserializeBrep(*brep) : Result<Shape>::Failure({});
            if (!shape) {
                throw std::runtime_error("The shape of " + node.name + " is damaged.");
            }
            node.shape = std::move(shape.value);
        }
        if (const auto children = j.find("children"); children != j.end()) {
            node.children = NodesFrom(*children, file);
        }
        nodes.push_back(std::move(node));
    }
    return nodes;
}

/// A question stays with a note while the author tries other kinds, but only a check asks it.
bool AsksForMore(const Note& note) { return note.kind == NoteKind::Check && note.question.has_value(); }

json ToJson(const Step& step) {
    json fasteners = json::array();
    for (const auto& each : step.fasteners) {
        fasteners.push_back({{"name", each.name}, {"size", each.size}, {"torque", each.torque}, {"count", each.count}});
    }
    json tools = json::array();
    for (const auto& tool : step.tools) {
        tools.push_back({{"name", tool.name}, {"setting", tool.setting}, {"count", tool.count}});
        if (!tool.picture.empty()) {
            tools.back()["picture"] = tool.picture;
        }
    }
    json notes = json::array();
    for (const auto& note : step.notes) {
        notes.push_back({{"kind", NameOf(kNoteKinds, note.kind)}, {"text", note.text}});
        if (AsksForMore(note)) {
            notes.back()["question"] = QuestionToJson(*note.question);
        }
    }
    json attachments = json::array();
    for (const auto& each : step.attachments) {
        attachments.push_back({{"kind", NameOf(kMediaKinds, each.kind)}, {"media", each.media}, {"caption", each.caption}});
        if (each.page != 1) {
            attachments.back()["page"] = each.page;
        }
    }
    json out{{"id", step.id},       {"title", step.title}, {"text", step.text},
             {"parts", step.parts}, {"tools", tools},      {"notes", notes},
             {"attachments", attachments}, {"fasteners", fasteners}};
    for (const auto& [part, side] : step.arrivals) {
        out["arrivals"][part] = {side.x, side.y, side.z};
    }
    for (const auto& [part, shapes] : step.shapes) {
        auto& list = out["shapes"][part] = json::array();
        for (const auto& shape : shapes) {
            list.push_back(PartShapeToJson(shape));
        }
    }
    if (!step.station.empty()) {
        out["station"] = step.station;
    }
    if (!step.place.empty()) {
        out["place"] = step.place;
    }
    if (!step.after.empty()) {
        out["after"] = step.after;
    }
    if (!step.hidden.empty()) {
        out["hidden"] = step.hidden;
    }
    if (!step.seeThrough.empty()) {
        out["seeThrough"] = step.seeThrough;
    }
    if (!step.phase.empty()) {
        out["phase"] = step.phase;
    }
    return out;
}

json ToJson(const std::vector<Station>& stations) {
    json all = json::array();
    for (const auto& station : stations) {
        json places = json::array();
        for (const auto& place : station.places) {
            places.push_back({{"id", place.id}, {"name", place.name}});
        }
        all.push_back({{"id", station.id}, {"name", station.name}, {"places", places}});
    }
    return all;
}

std::vector<Station> StationsFrom(const json& all) {
    std::vector<Station> stations;
    for (const auto& j : all) {
        Station station{j.at("id").get<std::string>(), j.at("name").get<std::string>(), {}};
        for (const auto& place : j.at("places")) {
            station.places.push_back({place.at("id").get<std::string>(), place.at("name").get<std::string>()});
        }
        stations.push_back(std::move(station));
    }
    return stations;
}

/// Only what differs from the standard
json ToJson(const Look& look) {
    json j = json::object();
    const std::array texts{std::pair{"font", &look.font}, std::pair{"main", &look.main}, std::pair{"text", &look.text}, std::pair{"panel", &look.panel},
                           std::pair{"page", &look.page}};
    for (const auto& [name, value] : texts) {
        if (!value->empty()) {
            j[name] = *value;
        }
    }
    if (look.textPercent != Look().textPercent) {
        j["textPercent"] = look.textPercent;
    }
    return j;
}

/// A value that cannot be read becomes the standard. Nobody should lose their steps because of a color.
Look LookFrom(const json& j) {
    if (!j.is_object()) {
        return {};
    }
    const auto text = [&j](const char* name) {
        const auto found = j.find(name);
        return found != j.end() && found->is_string() ? found->get<std::string>() : std::string();
    };
    Look look{text("font"), Look().textPercent, text("main"), text("text"), text("panel"), text("page")};
    if (const auto percent = j.find("textPercent"); percent != j.end() && percent->is_number_integer()) {
        look.textPercent = percent->get<int>();
    }
    return Cleaned(std::move(look));
}

bool Stretches(const Step& step) {
    return std::ranges::any_of(step.shapes, [](const auto& entry) {
        return std::ranges::any_of(entry.second, [](const PartShape& shape) { return shape.stretch != 1.0; });
    });
}

/// The words for what this project uses beyond version 1
std::vector<std::string> NeedsOf(const Project& project) {
    std::vector<std::string> needs;
    const auto isDivided = [](const Step& step) { return !step.station.empty() || !step.place.empty() || !step.after.empty(); };
    if (!project.stations.empty() || std::ranges::any_of(project.steps, isDivided)) {
        needs.emplace_back(kStations);
    }
    const auto asksForMore = [](const Step& step) { return std::ranges::any_of(step.notes, AsksForMore); };
    if (!project.checklists.empty() || project.shiftChecklists != ShiftChecklists() || std::ranges::any_of(project.steps, asksForMore)) {
        needs.emplace_back(kChecklists);
    }
    if (!project.flexible.empty() || std::ranges::any_of(project.steps, [](const Step& step) { return !step.shapes.empty(); })) {
        needs.emplace_back(kFlexible);
    }
    if (std::ranges::any_of(project.flexible, [](const auto& entry) { return entry.second.drawn.has_value(); })) {
        needs.emplace_back(kDrawnCables); // A word of its own, because Trial 3 knows flexible parts but would drop the routes.
    }
    if (std::ranges::any_of(project.flexible, [](const auto& entry) { return entry.second.kind == FlexibleKind::Plug; })) {
        needs.emplace_back(kPlugs);
    }
    if (std::ranges::any_of(project.flexible, [](const auto& entry) { return !entry.second.carries.empty(); })) {
        needs.emplace_back(kConnectors);
    }
    if (std::ranges::any_of(project.steps, Stretches)) {
        needs.emplace_back(kStretching);
    }
    if (!project.model.notShown.empty()) {
        needs.emplace_back(kNotShown);
    }
    if (!project.model.fixtures.empty()) {
        needs.emplace_back(kFixtures);
    }
    if (std::ranges::any_of(project.steps, [](const Step& step) { return !step.hidden.empty(); })) {
        needs.emplace_back(kHiddenInStep);
    }
    if (std::ranges::any_of(project.steps, [](const Step& step) { return !step.seeThrough.empty(); })) {
        needs.emplace_back(kSeeThrough);
    }
    if (!project.phases.empty()) {
        needs.emplace_back(kPhases);
    }
    return needs;
}

bool KnowsAll(const json& needs) {
    return std::ranges::all_of(needs, [](const json& need) {
        return std::ranges::any_of(kKnownNeeds, [&need](const char* known) { return need == known; });
    });
}

Step StepFrom(const json& j) {
    Step step;
    step.id = j.at("id").get<std::string>();
    step.title = j.at("title").get<std::string>();
    step.text = j.at("text").get<std::string>();
    step.parts = j.at("parts").get<std::vector<std::string>>();
    for (const auto& each : j.value("fasteners", json::array())) { // Not in the first files
        step.fasteners.push_back({each.at("name").get<std::string>(), each.at("size").get<std::string>(), each.at("torque").get<std::string>(),
                                  each.at("count").get<int>()});
    }
    for (const auto& tool : j.at("tools")) {
        step.tools.push_back({tool.at("name").get<std::string>(), tool.at("setting").get<std::string>(), tool.at("count").get<int>(),
                              tool.value("picture", std::string())}); // Not in the first files
    }
    for (const auto& note : j.at("notes")) {
        step.notes.push_back({KindFrom(kNoteKinds, note.at("kind").get<std::string>()), note.at("text").get<std::string>()});
        if (const auto question = note.find("question"); question != note.end()) {
            step.notes.back().question = QuestionFrom(*question);
        }
    }
    for (const auto& each : j.at("attachments")) {
        step.attachments.push_back({KindFrom(kMediaKinds, each.at("kind").get<std::string>()), each.at("media").get<std::string>(),
                                    each.at("caption").get<std::string>(), each.value("page", 1)});
    }
    const json arrivals = j.value("arrivals", json::object()); // Not in the first files
    for (const auto& [part, side] : arrivals.items()) {
        step.arrivals[part] = {side.at(0).get<double>(), side.at(1).get<double>(), side.at(2).get<double>()};
    }
    const json shapes = j.value("shapes", json::object());
    for (const auto& [part, list] : shapes.items()) {
        auto& all = step.shapes[part];
        for (const auto& shape : list) {
            all.push_back(PartShapeFrom(shape));
        }
    }
    step.station = j.value("station", std::string());
    step.place = j.value("place", std::string());
    step.after = j.value("after", std::vector<std::string>());
    step.hidden = j.value("hidden", std::set<std::string>());
    step.seeThrough = j.value("seeThrough", std::set<std::string>());
    step.phase = j.value("phase", std::string());
    return step;
}

} // namespace

std::string StepsToJson(const std::vector<Step>& steps) {
    json all = json::array();
    for (const auto& step : steps) {
        all.push_back(ToJson(step));
    }
    return all.dump();
}

bool IsReadOnly(const std::filesystem::path& file) {
    using std::filesystem::perms;
    std::error_code failed;
    const auto status = std::filesystem::status(file, failed);
    return !failed && std::filesystem::is_regular_file(status) &&
           (status.permissions() & (perms::owner_write | perms::group_write | perms::others_write)) == perms::none;
}

std::optional<FileState> StateOf(const std::filesystem::path& file) {
    std::error_code failed;
    FileState state;
    state.changed = std::filesystem::last_write_time(file, failed);
    if (!failed) {
        state.size = std::filesystem::file_size(file, failed);
    }
    return failed ? std::nullopt : std::optional(state);
}

Result<bool> SaveProject(const Project& project, const std::filesystem::path& path) {
    using Out = Result<bool>;
    // Linux would replace it all the same, because there only the folder has to allow that.
    if (IsReadOnly(path)) {
        return Out::Failure("The file " + Utf8(path.filename()) + " is read-only. Save the project under another name.");
    }
    try {
        std::vector<package::Entry> entries;
        const json nodes = ToJson(project.model.roots, entries);
        json steps = json::array();
        for (const auto& step : project.steps) {
            steps.push_back(ToJson(step));
        }
        const auto needs = NeedsOf(project);
        json j{{"format", kFormat},
               {"version", needs.empty() ? 1 : kProjectVersion},
               {"title", project.title},
               // Only the name of the model file, because its folder can tell who made it.
               {"model", {{"name", project.model.name}, {"file", Utf8(project.model.file.filename())}, {"nodes", nodes}}},
               {"steps", steps},
               {"nextStep", project.nextStep}};
        if (!needs.empty()) {
            j["needs"] = needs;
        }
        if (!project.model.notShown.empty()) {
            j["model"]["notShown"] = project.model.notShown;
        }
        if (!project.model.fixtures.empty()) {
            j["model"][kFixtures] = project.model.fixtures;
        }
        if (!project.model.chosenNames.empty()) {
            j["model"][kChosenNames] = project.model.chosenNames;
        }
        if (const json source = SourceToJson(project.model.source, path); !source.empty()) {
            j["model"][kSource] = source;
            if (!project.model.source->document.empty()) {
                j["model"][kSourceDocument] = project.model.source->document;
            }
        }
        if (!project.stations.empty()) {
            j["stations"] = ToJson(project.stations);
        }
        if (!project.phases.empty()) {
            j[kPhases] = PhasesToJson(project.phases);
        }
        for (const auto& [part, flexible] : project.flexible) {
            j["flexible"][part] = FlexiblePartToJson(flexible);
        }
        for (const auto& checklist : project.checklists) {
            j["checklists"].push_back(ChecklistToJson(checklist));
        }
        if (project.shiftChecklists != ShiftChecklists()) {
            j[kShiftChecklists] = {{"start", project.shiftChecklists.atStart}, {"end", project.shiftChecklists.atEnd}};
        }
        if (project.look != Look()) {
            j[kLook] = ToJson(project.look);
        }
        entries.insert(entries.begin(), {std::string(kProjectEntry), j.dump(1), 0});
        for (const auto& [name, bytes] : project.media) {
            entries.push_back({std::string(kMediaFolder) + name, bytes, 0});
        }
        const auto bytes = package::Write(entries);
        if (!bytes) {
            return Out::Failure("There is not enough memory to save the project.");
        }
        const auto problem = package::WriteSafely(path, *bytes);
        return problem.empty() ? Out::Success(true) : Out::Failure("The project cannot be saved. " + problem);
    } catch (const std::exception& problem) { // Text that is not UTF-8, or a shape
        return Out::Failure(std::string("The project cannot be saved. ") + problem.what());
    }
}

Result<Project> LoadProject(const std::filesystem::path& path) {
    using Out = Result<Project>;
    const std::string name = Utf8(path.filename());
    const std::string damaged = "The project " + name + " is damaged.";
    try {
        std::string problem;
        const auto file = package::Reader::OpenFile(path, &problem);
        if (!file) {
            return Out::Failure("The project " + name + " cannot be opened. " + problem);
        }
        const auto text = file->Read(kProjectEntry);
        const json j = text && !package::IsTooDeep(*text) ? json::parse(*text, nullptr, false) : json();
        if (!j.is_object() || j.value("format", json()) != kFormat) {
            return Out::Failure(name + " is not an Instructor project, or it is damaged.");
        }
        if (j.at("version").get<int>() > kProjectVersion || !KnowsAll(j.value("needs", json::array()))) {
            return Out::Failure("The project " + name + " was saved by a newer version of Instructor.");
        }
        Project project;
        project.title = j.at("title").get<std::string>();
        const auto& model = j.at("model");
        project.model.name = model.at("name").get<std::string>();
        const auto from = model.at("file").get<std::string>();
        project.model.file = std::filesystem::path(std::u8string(from.begin(), from.end()));
        project.model.roots = NodesFrom(model.at("nodes"), *file);
        project.model.notShown = model.value("notShown", std::vector<std::string>());
        project.model.fixtures = model.value(kFixtures, std::set<std::string>());
        project.model.chosenNames = model.value(kChosenNames, std::map<std::string, std::string>());
        project.model.source = SourceFrom(model.value(kSource, json()), path);
        if (const auto document = model.find(kSourceDocument); project.model.source && document != model.end() && document->is_string()) {
            project.model.source->document = document->get<std::string>();
        }
        if (!project.model.notShown.empty()) {
            project.model.warnings = {NotShownText(project.model)};
        }
        for (const auto& step : j.at("steps")) {
            project.steps.push_back(StepFrom(step));
        }
        project.stations = StationsFrom(j.value("stations", json::array()));
        project.phases = PhasesFrom(j.value(kPhases, json::array()));
        project.OrderByPhases();
        const json flexible = j.value("flexible", json::object());
        for (const auto& [part, value] : flexible.items()) {
            project.flexible.emplace(part, FlexiblePartFrom(value));
        }
        for (const auto& checklist : j.value("checklists", json::array())) {
            project.checklists.push_back(ChecklistFrom(checklist));
        }
        const json shifts = j.value(kShiftChecklists, json::object());
        project.shiftChecklists = {shifts.value("start", true), shifts.value("end", true)};
        project.look = LookFrom(j.value(kLook, json()));
        project.nextStep = j.at("nextStep").get<int>();
        for (const auto& entry : file->Names()) {
            if (entry.starts_with(kMediaFolder) && entry.size() > kMediaFolder.size()) {
                auto bytes = file->Read(entry);
                if (!bytes) {
                    return Out::Failure(damaged);
                }
                project.media.emplace(entry.substr(kMediaFolder.size()), std::move(*bytes));
            }
        }
        return Out::Success(std::move(project));
    } catch (const std::exception&) {
        return Out::Failure(damaged);
    }
}

} // namespace instructor::core
