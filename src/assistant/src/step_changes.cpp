#include "instructor/assistant/step_changes.hpp"

#include "instructor/assistant/schema.hpp"
#include "instructor/core/fasteners.hpp"
#include "instructor/core/fixtures.hpp"
#include "instructor/core/step_sight.hpp"

#include <algorithm>
#include <array>
#include <set>
#include <stdexcept>
#include <utility>

namespace instructor::assistant {

namespace {

using nlohmann::json;
using Out = core::Result<std::size_t>;

struct Side {
    const char* name;
    core::Direction direction;
};
constexpr std::array kSides{Side{"above", {0, 0, 1}}, Side{"below", {0, 0, -1}}, Side{"front", {0, -1, 0}}, Side{"back", {0, 1, 0}},
                            Side{"right", {1, 0, 0}}, Side{"left", {-1, 0, 0}},  Side{"still", {0, 0, 0}}};

/// Says what is wrong with the wishes of the AI program. It never leaves this file.
class Refused : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

std::vector<core::Step>::iterator FindStep(core::Project& project, const std::string& id) {
    const auto found = std::ranges::find(project.steps, id, &core::Step::id);
    if (found == project.steps.end()) {
        throw Refused("There is no step with the ID " + id + ". get_instruction shows the IDs.");
    }
    return found;
}

std::size_t PositionAfter(core::Project& project, const std::string& after) {
    if (after.empty()) {
        return project.steps.size();
    }
    return after == "start" ? 0 : static_cast<std::size_t>(FindStep(project, after) - project.steps.begin()) + 1;
}

/// A step cannot wait for a later one.
void DropLaterWaits(core::Project& project) {
    std::set<std::string> earlier;
    for (auto& step : project.steps) {
        std::erase_if(step.after, [&earlier](const auto& id) { return !earlier.contains(id); });
        earlier.insert(step.id);
    }
}

void SetParts(core::Project& project, core::Step& step, const json& ids) {
    std::vector<std::string> parts;
    for (const auto& each : ids) {
        const auto id = each.get<std::string>();
        if (!core::FindNode(project.model, id)) {
            throw Refused("The model has no part with the ID \"" + id + "\". Use the IDs that list_parts gives.");
        }
        if (core::IsFixture(project.model, id)) {
            throw Refused("\"" + id + "\" is marked as an assembly fixture, or is in one, so no step adds it. Name it in the text instead.");
        }
        if (std::ranges::any_of(parts, [&id](const auto& other) { return core::IsInNode(id, other) || core::IsInNode(other, id); })) {
            throw Refused("The part \"" + id + "\" is in the same step twice.");
        }
        for (const auto& other : project.steps) {
            if (&other != &step && std::ranges::any_of(other.parts, [&id](const auto& part) { return core::IsInNode(id, part) || core::IsInNode(part, id); })) {
                throw Refused("The part \"" + id + "\", or something in it, is already in the step " + other.id + ", \"" + other.title + "\".");
            }
        }
        parts.push_back(id);
    }
    const bool wasFilled = step.fasteners == core::FastenersIn(project.model, step);
    step.parts = std::move(parts);
    if (wasFilled) { // Nobody has changed the list, so it follows the parts.
        step.fasteners = core::FastenersIn(project.model, step);
    }
    const auto isGone = [&step](const auto& entry) { return std::ranges::find(step.parts, entry.first) == step.parts.end(); };
    std::erase_if(step.arrivals, isGone);
}

void SetTools(core::Project& project, core::Step& step, const json& tools, const ToolPictures& pictures) {
    std::vector<core::Tool> wanted;
    for (const auto& each : tools) {
        core::Tool tool{each.at("name").get<std::string>(), each.value("setting", std::string()), each.value("count", 1)};
        const auto old = std::ranges::find_if(step.tools, [&tool](const auto& other) { return other.name == tool.name && other.setting == tool.setting; });
        if (old != step.tools.end()) {
            tool.picture = old->picture; // It can be a photo of the person.
        } else if (const auto known = tools::FindTool(tool.name, tool.setting); known && pictures) {
            if (auto bytes = pictures(*known); !bytes.empty()) {
                tool.picture = project.AddMedia(tools::PictureFile(*known), std::move(bytes));
            }
        }
        wanted.push_back(std::move(tool));
    }
    step.tools = std::move(wanted);
}

void SetFasteners(core::Step& step, const json& fasteners) {
    step.fasteners.clear();
    for (const auto& each : fasteners) {
        step.fasteners.push_back({each.at("name").get<std::string>(), each.value("size", std::string()), each.value("torque", std::string()), each.value("count", 1)});
    }
}

void SetNotes(core::Step& step, const json& notes) {
    std::erase_if(step.notes, [](const auto& note) { return !note.question; }); // Questions to the operator stay as the person made them.
    for (const auto& each : notes) {
        const auto kind = each.at("kind").get<std::string>();
        const auto known = kind == "caution"   ? core::NoteKind::Caution
                           : kind == "warning" ? core::NoteKind::Warning
                           : kind == "check"   ? core::NoteKind::Check
                                               : core::NoteKind::Info;
        step.notes.push_back({known, each.at("text").get<std::string>()});
    }
}

void SetArrivals(core::Step& step, const json& arrivals) {
    step.arrivals.clear();
    for (const auto& each : arrivals) {
        const auto part = each.at("part").get<std::string>();
        if (std::ranges::find(step.parts, part) == step.parts.end()) {
            throw Refused("comes_from names the part \"" + part + "\", which is not among the parts of the step.");
        }
        step.arrivals[part] = std::ranges::find_if(kSides, [&each](const auto& side) { return each.at("side") == side.name; })->direction;
    }
}

/// Replaces the parts that the step shows in this way.
void SetSight(const core::Project& project, core::Step& step, const json& ids, core::Sight sight) {
    (sight == core::Sight::Hidden ? step.hidden : step.seeThrough).clear();
    for (const auto& each : ids) {
        const auto id = each.get<std::string>();
        if (!core::FindNode(project.model, id)) {
            throw Refused("The model has no part with the ID \"" + id + "\". Use the IDs that list_parts gives.");
        }
        core::SetSight(project.model, step, id, sight);
    }
}

void Apply(core::Project& project, core::Step& step, const json& fields, const ToolPictures& pictures) {
    if (fields.contains("title")) {
        step.title = fields["title"].get<std::string>();
        if (step.title.empty()) {
            throw Refused("A step needs a title.");
        }
    }
    if (fields.contains("text")) {
        step.text = fields["text"].get<std::string>();
    }
    if (fields.contains("parts")) {
        SetParts(project, step, fields["parts"]);
    }
    if (fields.contains("tools")) {
        SetTools(project, step, fields["tools"], pictures);
    }
    if (fields.contains("fasteners")) {
        SetFasteners(step, fields["fasteners"]);
    }
    if (fields.contains("notes")) {
        SetNotes(step, fields["notes"]);
    }
    if (fields.contains("comes_from")) {
        SetArrivals(step, fields["comes_from"]);
    }
    if (fields.contains("hidden")) {
        SetSight(project, step, fields["hidden"], core::Sight::Hidden);
    }
    if (fields.contains("see_through")) {
        SetSight(project, step, fields["see_through"], core::Sight::SeeThrough);
    }
}

/// Does the work, and puts back everything that it changed when it is refused.
template <typename Work>
Out AllOrNothing(core::Project& project, const Work& work) {
    const auto steps = project.steps;
    const auto nextStep = project.nextStep;
    const auto phases = project.phases;
    try {
        const std::size_t first = work();
        DropLaterWaits(project);
        return Out::Success(first);
    } catch (const Refused& refused) {
        project.steps = steps;
        project.nextStep = nextStep;
        project.phases = phases;
        return Out::Failure(refused.what());
    }
}

} // namespace

json StepSchema() {
    auto count = Property("integer", "How many");
    count["minimum"] = 1;
    json sides = json::array();
    for (const auto& side : kSides) {
        sides.push_back(side.name);
    }
    const auto text = Property("string", "In plain words");
    return ObjectWith(
        {{"title", Property("string", "Short, such as \"Bolt the motor to the bracket\"")},
         {"text", Property("string", "What to do, in short sentences")},
         {"parts", ListOf(Property("string", "An ID from list_parts"), "What this step adds. An assembly stands for everything in it, so name one only when it "
                                                                        "arrives ready-made or was built in earlier work")},
         {"tools", ListOf(ObjectWith({{"name", Property("string", "As in list_tools if it is there, because then it gets a picture")},
                                      {"setting", Property("string", "Its size or what it is set to, such as \"5 mm\"")},
                                      {"count", count}},
                                     {"name"}),
                          "What the operator needs in the hand")},
         {"fasteners", ListOf(ObjectWith({{"name", text},
                                          {"size", Property("string", "Such as \"M6 x 20\"")},
                                          {"torque", Property("string", "Only when the person or a document gave it. Never a guess")},
                                          {"count", count}},
                                         {"name"}),
                              "Leave this out to have it filled from the names of the parts")},
         {"notes", ListOf(ObjectWith({{"kind", OneOf({"info", "caution", "warning", "check"}, "caution: something can break. warning: someone can get hurt. "
                                                                                             "check: the operator confirms it before going on")},
                                      {"text", text}},
                                     {"kind", "text"}),
                          "What to know or to check")},
         {"comes_from", ListOf(ObjectWith({{"part", Property("string", "One of the parts of this step")},
                                           {"side", OneOf(sides, "still: it does not move")}},
                                          {"part", "side"}),
                               "From where a part moves to its place in the animation. Leave it out when Spark Assembler may choose")},
         {"hidden", ListOf(Property("string", "An ID from list_parts"), "Parts that are in place, but would cover the work, so this step does not draw them. "
                                                                         "The operator is told so. A step always shows the parts that it adds")},
         {"see_through", ListOf(Property("string", "An ID from list_parts"), "The same, but these stay visible as if made of glass. Good for a housing with "
                                                                              "the work inside")}},
        {"title"});
}

Out AddSteps(core::Project& project, const json& steps, const std::string& after, const ToolPictures& pictures) {
    if (steps.empty()) {
        return Out::Failure("There are no steps to add.");
    }
    return AllOrNothing(project, [&] {
        const auto first = PositionAfter(project, after);
        for (std::size_t i = 0; i < steps.size(); ++i) {
            try {
                Apply(project, project.AddStep(first + i), steps[i], pictures);
            } catch (const Refused& refused) {
                throw Refused("Nothing was added, because of step " + std::to_string(i + 1) + " of these. " + refused.what());
            }
        }
        return first;
    });
}

Out ChangeStep(core::Project& project, const std::string& id, const json& fields, const ToolPictures& pictures) {
    return AllOrNothing(project, [&] {
        const auto step = FindStep(project, id);
        Apply(project, *step, fields, pictures);
        return static_cast<std::size_t>(step - project.steps.begin());
    });
}

Out RemoveSteps(core::Project& project, const std::vector<std::string>& ids) {
    return AllOrNothing(project, [&] {
        std::size_t first = project.steps.size();
        for (const auto& id : ids) {
            const auto position = static_cast<std::size_t>(FindStep(project, id) - project.steps.begin());
            project.RemoveStep(position);
            first = std::min(first, position);
        }
        return std::min(first, project.steps.empty() ? 0 : project.steps.size() - 1);
    });
}

Out MoveStep(core::Project& project, const std::string& id, const std::string& after) {
    return AllOrNothing(project, [&] {
        const auto from = static_cast<std::size_t>(FindStep(project, id) - project.steps.begin());
        if (id == after) {
            return from;
        }
        auto to = PositionAfter(project, after);
        to -= to > from ? 1 : 0; // The step itself is no longer before it.
        project.MoveStep(from, to);
        return to;
    });
}

json PhasesSchema() {
    return ListOf(ObjectWith({{"name", Property("string", "Short, such as \"Mount the motor\"")},
                              {"first_step", Property("string", "The ID of the step that it begins with")}},
                             {"name", "first_step"}),
                  "In the order of their steps. An empty list removes all phases");
}

Out SetPhases(core::Project& project, const json& phases) {
    return AllOrNothing(project, [&] {
        const auto old = project.phases;
        project.SetPhases({});
        std::size_t next = 0; // Each phase has to begin behind the one before it.
        std::size_t first = 0;
        for (const auto& each : phases) {
            const auto name = each.at("name").get<std::string>();
            if (name.empty()) {
                throw Refused("A phase needs a name.");
            }
            if (std::ranges::find(project.phases, name, &core::Phase::name) != project.phases.end()) {
                throw Refused("There are two phases with the name \"" + name + "\".");
            }
            const auto position = static_cast<std::size_t>(FindStep(project, each.at("first_step").get<std::string>()) - project.steps.begin());
            if (position < next) {
                throw Refused("The phase \"" + name + "\" does not begin behind the first step of the phase before it. Give the phases in the order of the steps, each with a first "
                              "step of its own.");
            }
            first = project.phases.empty() ? position : first;
            next = position + 1;
            const auto id = project.StartPhase(position, name);
            if (const auto known = std::ranges::find(old, name, &core::Phase::name); known != old.end()) {
                std::ranges::find(project.phases, id, &core::Phase::id)->id = known->id;
                std::ranges::for_each(project.steps, [&](auto& step) { step.phase = step.phase == id ? known->id : step.phase; });
            }
        }
        return first;
    });
}

} // namespace instructor::assistant
