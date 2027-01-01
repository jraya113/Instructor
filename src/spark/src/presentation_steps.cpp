#include "presentation_steps.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace instructor::spark {

namespace {

using nlohmann::json;

/// The view whose steps count. Null when no view has steps.
const json* ViewWithSteps(const json& presentation) {
    const auto hasSteps = [](const json& view) { return view.contains("steps") && !view.at("steps").empty(); };
    const json* first = nullptr;
    for (const auto& view : presentation.at("views")) {
        if (hasSteps(view)) {
            if (view.value("id", json()) == presentation.value("shown", json())) {
                return &view;
            }
            first = first ? first : &view;
        }
    }
    return first;
}

std::string TextIn(const json& from, const char* name) {
    return from.value(name, std::string());
}

/// A count or a page. They start at 1.
int NumberIn(const json& from, const char* name) {
    return static_cast<int>(std::clamp<std::int64_t>(from.value(name, std::int64_t{1}), 1, std::numeric_limits<int>::max()));
}

core::NoteKind NoteKindFrom(const std::string& name) {
    constexpr std::array kKinds{std::pair{std::string_view("caution"), core::NoteKind::Caution}, std::pair{std::string_view("warning"), core::NoteKind::Warning},
                                std::pair{std::string_view("check"), core::NoteKind::Check}};
    const auto kind = std::find_if(kKinds.begin(), kKinds.end(), [&](const auto& each) { return each.first == name; });
    return kind == kKinds.end() ? core::NoteKind::Info : kind->second; // Also for kinds of later versions
}

std::optional<core::MediaKind> MediaKindFrom(const std::string& name) {
    constexpr std::array kKinds{std::pair{std::string_view("picture"), core::MediaKind::Picture}, std::pair{std::string_view("video"), core::MediaKind::Video},
                                std::pair{std::string_view("audio"), core::MediaKind::Audio}, std::pair{std::string_view("drawing"), core::MediaKind::Drawing}};
    const auto kind = std::find_if(kKinds.begin(), kKinds.end(), [&](const auto& each) { return each.first == name; });
    return kind == kKinds.end() ? std::nullopt : std::optional(kind->second);
}

/// Takes a media file over. Gives its name in the project, or nothing when it is missing or damaged.
std::string TakeMedia(const Document& presentation, const std::string& name, core::Project& project) {
    auto bytes = presentation.entries ? presentation.entries->Read("media/" + name) : std::nullopt;
    if (!bytes) {
        project.model.warnings.push_back("The file " + name + " of the presentation is missing or damaged.");
        return {};
    }
    return project.AddMedia(name, std::move(*bytes));
}

void AddInstructions(const Document& presentation, const json& from, core::Step& step, core::Project& project) {
    step.text = TextIn(from, "text");
    for (const auto& each : from.value("fasteners", json::array())) {
        step.fasteners.push_back({TextIn(each, "name"), TextIn(each, "size"), TextIn(each, "torque"), NumberIn(each, "count")});
    }
    for (const auto& each : from.value("tools", json::array())) {
        const auto picture = TextIn(each, "picture");
        step.tools.push_back({TextIn(each, "name"), TextIn(each, "setting"), NumberIn(each, "count"),
                              picture.empty() ? std::string() : TakeMedia(presentation, picture, project)});
    }
    for (const auto& each : from.value("notes", json::array())) {
        step.notes.push_back({NoteKindFrom(TextIn(each, "kind")), TextIn(each, "text")});
    }
    for (const auto& each : from.value("attachments", json::array())) {
        const auto kind = MediaKindFrom(TextIn(each, "kind"));
        if (!kind) {
            project.model.warnings.push_back("A file of the kind " + TextIn(each, "kind") + " is left out, because Spark Assembler does not know it.");
            continue;
        }
        if (auto media = TakeMedia(presentation, TextIn(each, "media"), project); !media.empty()) {
            step.attachments.push_back({*kind, std::move(media), TextIn(each, "caption"), NumberIn(each, "page")});
        }
    }
}

/// Takes the ID over, unless another step has it. New steps must never get an ID that is there already.
void SetId(const std::string& id, core::Step& step, core::Project& project) {
    const bool isTaken = std::any_of(project.steps.begin(), project.steps.end(), [&](const auto& other) { return other.id == id; });
    if (id.empty() || isTaken) {
        return;
    }
    step.id = id;
    constexpr std::string_view kStart = "step-";
    int number = 0;
    if (id.starts_with(kStart) && std::from_chars(id.data() + kStart.size(), id.data() + id.size(), number).ec == std::errc() &&
        number >= project.nextStep && number < std::numeric_limits<int>::max()) {
        project.nextStep = number + 1;
    }
}

} // namespace

bool HasSteps(const Document& presentation) {
    return ViewWithSteps(presentation.text) != nullptr;
}

void AddSteps(const Document& presentation, core::Project& project) {
    const auto* view = ViewWithSteps(presentation.text);
    if (!view) {
        return;
    }
    for (const auto& from : view->at("steps")) {
        auto& step = project.AddStep(project.steps.size());
        SetId(TextIn(from, "id"), step, project);
        AddInstructions(presentation, from, step, project);
        step.title = from.at("title").get<std::string>();
        step.parts = from.at("bodies").get<std::vector<std::string>>();
        if (step.title.empty() && !step.parts.empty()) {
            const auto* part = FindNode(project.model, step.parts.front());
            step.title = part ? part->name : std::string();
        }
    }
}

} // namespace instructor::spark
