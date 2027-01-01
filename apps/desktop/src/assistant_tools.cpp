// The tools that AI programs have to look at the model and to write steps. Those for files are in assistant_files.cpp.
#include "assistant_tools.hpp"

#include "assistant_connection.hpp"
#include "assistant_files.hpp"
#include "main_window.hpp"
#include "tool_dialog.hpp"

#include "instructor/assistant/instruction_check.hpp"
#include "instructor/assistant/model_report.hpp"
#include "instructor/assistant/schema.hpp"
#include "instructor/assistant/step_changes.hpp"
#include "instructor/core/step_sight.hpp"
#include "instructor/viewer/model_painter.hpp"

#include <QOpenGLContext>

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <utility>

namespace instructor::desktop {

namespace {

using assistant::ListOf;
using assistant::ObjectWith;
using assistant::OneOf;
using assistant::Property;
using assistant::Tool;
using assistant::ToolAnswer;
using nlohmann::json;

std::string Dump(const json& value) {
    return value.dump(-1, ' ', false, json::error_handler_t::replace);
}

ToolAnswer Failed(std::string why) {
    return {false, std::move(why)};
}

std::vector<std::string> IdsIn(const json& arguments, const char* field) {
    return arguments.value(field, std::vector<std::string>());
}

/// What takes long to find out about a model. Used in the thread of the window only
class ModelCache {
public:
    const assistant::PartBoxes& Boxes(const core::Model& model) {
        Keep(model);
        return *boxes_;
    }
    viewer::ModelPainter& Painter(const core::Model& model) {
        Keep(model);
        if (!painter_) {
            painter_ = std::make_unique<viewer::ModelPainter>(model);
        }
        return *painter_;
    }

private:
    void Keep(const core::Model& model) {
        if (!boxes_ || !boxes_->Fit(model)) {
            boxes_ = std::make_unique<assistant::PartBoxes>(model);
            painter_.reset();
        }
    }

    std::unique_ptr<assistant::PartBoxes> boxes_;
    std::unique_ptr<viewer::ModelPainter> painter_;
};

/// Gives Qt its OpenGL context back after VTK has used its own.
class KeepContext {
public:
    KeepContext() : context_(QOpenGLContext::currentContext()), surface_(context_ ? context_->surface() : nullptr) {}
    ~KeepContext() {
        if (context_ && surface_) {
            context_->makeCurrent(surface_);
        }
    }
    KeepContext(const KeepContext&) = delete;
    KeepContext& operator=(const KeepContext&) = delete;

private:
    QOpenGLContext* context_;
    QSurface* surface_;
};

constexpr std::array<std::pair<const char*, viewer::Side>, 7> kSides{{{"isometric", viewer::Side::Isometric}, {"front", viewer::Side::Front},
                                                                      {"back", viewer::Side::Back}, {"left", viewer::Side::Left},
                                                                      {"right", viewer::Side::Right}, {"top", viewer::Side::Top},
                                                                      {"bottom", viewer::Side::Bottom}}};

/// The box around these parts with some room, for the camera
std::optional<std::array<double, 6>> AreaOf(const std::set<std::string>& ids, const assistant::PartBoxes& boxes) {
    std::optional<std::array<double, 6>> area;
    for (const auto& id : ids) {
        if (const auto box = boxes.Of(id)) {
            const std::array<double, 6> one{box->min.x, box->max.x, box->min.y, box->max.y, box->min.z, box->max.z};
            if (!area) {
                area = one;
            }
            for (std::size_t i = 0; i < one.size(); i += 2) {
                (*area)[i] = std::min((*area)[i], one[i]);
                (*area)[i + 1] = std::max((*area)[i + 1], one[i + 1]);
            }
        }
    }
    return area;
}

ToolAnswer Look(const core::Project& project, const json& arguments, ModelCache& cache) {
    viewer::PictureWish wish;
    const auto from = arguments.value("view", std::string("isometric"));
    wish.from = std::ranges::find_if(kSides, [&from](const auto& side) { return from == side.first; })->second;
    wish.explosion = std::clamp(arguments.value("explode", 0.0), 0.0, 1.0);
    if (const auto id = arguments.value("step", std::string()); !id.empty()) {
        const auto step = std::ranges::find(project.steps, id, &core::Step::id);
        if (step == project.steps.end()) {
            return Failed("There is no step with the ID " + id + ".");
        }
        const auto position = static_cast<std::size_t>(step - project.steps.begin());
        const auto missing = project.PartsStillMissing(position);
        const auto sight = core::SightIn(project, position);
        wish.seeThrough = sight.seeThrough;
        wish.parts.emplace();
        for (const auto* part : core::PartsOf(project.model)) {
            if (!missing.contains(part->id) && !sight.hidden.contains(part->id)) {
                wish.parts->insert(part->id);
            }
        }
        wish.highlighted.insert(step->parts.begin(), step->parts.end());
    }
    if (const auto parts = IdsIn(arguments, "parts"); !parts.empty()) {
        wish.parts = std::set<std::string>(parts.begin(), parts.end());
    }
    if (const auto highlighted = IdsIn(arguments, "highlight"); !highlighted.empty()) {
        wish.highlighted = std::set<std::string>(highlighted.begin(), highlighted.end());
    }
    for (const auto* ids : {wish.parts ? &*wish.parts : nullptr, &wish.highlighted}) {
        const auto wrong = ids ? std::ranges::find_if(*ids, [&](const auto& id) { return !core::FindNode(project.model, id); }) : std::set<std::string>::iterator();
        if (ids && wrong != ids->end()) {
            return Failed("The model has no part with the ID \"" + *wrong + "\".");
        }
    }
    if (arguments.value("close_up", false) && wish.explosion == 0.0) {
        wish.area = AreaOf(wish.highlighted, cache.Boxes(project.model));
    }
    const KeepContext context;
    auto picture = cache.Painter(project.model).Picture(wish);
    return picture.empty() ? Failed("There is nothing to see.") : ToolAnswer{true, {}, std::move(picture)};
}

json LibraryTools(const std::string& search) {
    json list = json::array();
    const auto wanted = QString::fromStdString(search);
    for (const auto& kind : tools::ToolKinds()) {
        if (QString::fromStdString(kind.name).contains(wanted, Qt::CaseInsensitive)) {
            list.push_back({{"name", kind.name}, {kind.isSizeTheSetting ? "settings" : "sizes", kind.sizes}});
        }
    }
    return list;
}

/// Makes tools whose work is done in the thread of the window.
class ToolMaker {
public:
    ToolMaker(MainWindow& window, AssistantConnection& connection) : window_(window), connection_(connection) {}

    using Work = std::function<ToolAnswer(const json& arguments)>;
    using Change = std::function<core::Result<std::size_t>(core::Project& project, const json& arguments)>;

    void Add(const char* name, const char* description, json schema, bool changes, Work work) {
        tools_.push_back({name, description, std::move(schema), changes, [&connection = connection_, work = std::move(work)](const json& arguments) {
                              ToolAnswer answer;
                              return connection.InWindow([&] { answer = work(arguments); }) ? answer : Failed("Author has ended the connection.");
                          }});
    }

    /// A tool that changes steps. The answer has the new steps, or what went wrong.
    void AddChange(const char* name, const char* description, json schema, Change change) {
        Add(name, description, std::move(schema), true, [&window = window_, change = std::move(change)](const json& arguments) {
            const auto first = window.ChangeSteps([&](core::Project& project) { return change(project, arguments); });
            if (!first) {
                return Failed(first.error);
            }
            json steps = json::array();
            for (const auto& step : window.Project().steps) {
                steps.push_back({{"id", step.id}, {"title", step.title}});
                if (const auto* phase = window.Project().PhaseOf(step)) {
                    steps.back()["phase"] = phase->name;
                }
            }
            return ToolAnswer{true, Dump({{"steps", steps}, {"to_fix", assistant::CheckInstruction(window.Project())}})};
        });
    }

    std::vector<Tool> Take() { return std::move(tools_); }

private:
    MainWindow& window_;
    AssistantConnection& connection_;
    std::vector<Tool> tools_;
};

void AddLooking(ToolMaker& make, MainWindow& window) {
    const auto cache = std::make_shared<ModelCache>();
    const auto withModel = [&window](ToolMaker::Work work) {
        return [&window, work = std::move(work)](const json& arguments) {
            return window.Project().model.roots.empty() ? Failed("No model is open in Author. Use get_model_from_cad or open_model.") : work(arguments);
        };
    };
    const auto answer = [](const core::Result<json>& result) { return result ? ToolAnswer{true, Dump(result.value)} : Failed(result.error); };

    make.Add("get_instruction", "The instruction that is open in Author: its title and all steps, with their IDs and what they have.", ObjectWith(json::object()), false,
             withModel([&window](const json&) { return ToolAnswer{true, Dump(assistant::DescribeInstruction(window.Project()))}; }));
    make.Add("list_parts",
             "The tree of the model: names, IDs, sizes (along x, y and z) and centers in millimeters. Equal parts beside each other are one entry with several IDs. "
             "\"fastener\" is a guess from the name.",
             ObjectWith({{"in", Property("string", "The ID of an assembly, to see only what is in it")},
                         {"depth", Property("integer", "How many levels of assemblies to open")},
                         {"search", Property("string", "Only parts with this in their name")}}),
             false, withModel([&window, cache, answer](const json& arguments) {
                 const auto& project = window.Project();
                 assistant::PartsWanted wanted{arguments.value("in", std::string()), arguments.value("search", std::string())};
                 if (arguments.contains("depth")) {
                     wanted.depth = std::clamp(arguments["depth"].get<int>(), 1, 100);
                 }
                 return answer(assistant::DescribeParts(project, wanted, cache->Boxes(project.model)));
             }));
    make.Add("find_neighbors", "Which parts touch these parts, overlap them (as a screw does in its thread) or are close to them. Shows what a screw or a pin holds together.",
             ObjectWith({{"parts", ListOf(Property("string", "The ID of a part or an assembly"), "At most 60 parts")},
                         {"within", Property("number", "How close, in millimeters. 0.2 without it")}},
                        {"parts"}),
             false, withModel([&window, cache, answer](const json& arguments) {
                 const auto& project = window.Project();
                 constexpr double kFarthest = 50.0;
                 return answer(assistant::DescribeNeighbors(project, IdsIn(arguments, "parts"), std::clamp(arguments.value("within", 0.2), 0.0, kFarthest), cache->Boxes(project.model)));
             }));
    json sides = json::array();
    for (const auto& side : kSides) {
        sides.push_back(side.first);
    }
    make.Add("look", "A picture of the model, or of how far it is built in a step, with the new parts of that step highlighted. The person's own view does not change.",
             ObjectWith({{"view", OneOf(sides, "From where. isometric is from the front, right and above")},
                         {"step", Property("string", "The ID of a step. Shows the parts that are there by then")},
                         {"parts", ListOf(Property("string", "The ID of a part or an assembly"), "Shows only these, for example to see inside")},
                         {"highlight", ListOf(Property("string", "The ID of a part or an assembly"), "Shows these in another color")},
                         {"close_up", Property("boolean", "Fills the picture with the highlighted parts")},
                         {"explode", Property("number", "From 0, everything in its place, to 1, fully apart")}}),
             false, withModel([&window, cache](const json& arguments) { return Look(window.Project(), arguments, *cache); }));
    make.Add("check_instruction", "What is still missing or cannot be right: parts in no step or in several, steps without a text, fasteners without a torque.", ObjectWith(json::object()), false,
             withModel([&window](const json&) { return ToolAnswer{true, Dump({{"to_fix", assistant::CheckInstruction(window.Project())}})}; }));
    make.Add("list_tools", "The hand tools that Spark Assembler has pictures of, with their names and settings for add_steps.",
             ObjectWith({{"search", Property("string", "Only names with this, such as \"wrench\"")}}), false,
             [](const json& arguments) { return ToolAnswer{true, Dump(LibraryTools(arguments.value("search", std::string())))}; });
    make.Add("show_step", "Shows a step to the person in Author and plays its movement.", ObjectWith({{"step", Property("string", "The ID of the step")}}, {"step"}), false,
             [&window](const json& arguments) {
                 const auto& steps = window.Project().steps;
                 const auto step = std::ranges::find(steps, arguments["step"].get<std::string>(), &core::Step::id);
                 if (step == steps.end()) {
                     return Failed("There is no step with this ID.");
                 }
                 window.ShowStep(static_cast<std::size_t>(step - steps.begin()));
                 return ToolAnswer{true, "The person sees it now."};
             });
}

void AddWriting(ToolMaker& make, MainWindow& window) {
    const assistant::ToolPictures pictures = [](const tools::ToolChoice& tool) { return PictureOfTool(tool).toStdString(); };
    const auto after = Property("string", "The ID of the step before it, or \"start\". At the end without it");
    const auto id = Property("string", "The ID of the step");
    auto fields = assistant::StepSchema();
    make.AddChange("add_steps", "Adds steps in this order. Add many at once. Nothing is added when one of them has a mistake.",
                   ObjectWith({{"steps", ListOf(fields, "The new steps")}, {"after", after}}, {"steps"}),
                   [pictures](core::Project& project, const json& arguments) {
                       return assistant::AddSteps(project, arguments["steps"], arguments.value("after", std::string()), pictures);
                   });
    fields["required"] = json::array();
    make.AddChange("change_step", "Changes the given fields of a step. A list replaces the whole list. The other fields stay.",
                   ObjectWith({{"step", id}, {"fields", fields}}, {"step", "fields"}), [pictures](core::Project& project, const json& arguments) {
                       return assistant::ChangeStep(project, arguments["step"].get<std::string>(), arguments["fields"], pictures);
                   });
    make.AddChange("remove_steps", "Removes steps. The parts stay in the model.", ObjectWith({{"steps", ListOf(id, "Which ones")}}, {"steps"}),
                   [](core::Project& project, const json& arguments) { return assistant::RemoveSteps(project, IdsIn(arguments, "steps")); });
    make.AddChange("move_step", "Moves a step to another place in the order.", ObjectWith({{"step", id}, {"after", after}}, {"step"}),
                   [](core::Project& project, const json& arguments) { return assistant::MoveStep(project, arguments["step"].get<std::string>(), arguments.value("after", std::string())); });
    make.AddChange("set_phases",
                   "Groups the steps into phases, such as \"Build the frame\", which people see above the steps. This replaces all phases, so give the ones to keep too. A phase goes on "
                   "until the next one begins. Steps before the first one have no phase. The order of the steps stays. Worth it for long instructions, not for a few steps.",
                   ObjectWith({{"phases", assistant::PhasesSchema()}}, {"phases"}),
                   [](core::Project& project, const json& arguments) { return assistant::SetPhases(project, arguments["phases"]); });
    make.AddChange("set_title", "Names the instruction.", ObjectWith({{"title", Property("string", "The new title")}}, {"title"}),
                   [](core::Project& project, const json& arguments) {
                       project.title = arguments["title"].get<std::string>();
                       return core::Result<std::size_t>::Success(0);
                   });
    make.Add("mark_fixtures",
             "Marks parts or assemblies as assembly fixtures, which hold the product and are no part of it, or makes them normal parts again. Marking takes them out of all steps, and "
             "take_back does not undo it. Only after the person said yes to these parts.",
             ObjectWith({{"parts", ListOf(Property("string", "The ID of a part or an assembly"), "Which ones")}, {"are_fixtures", Property("boolean", "false for normal parts. true without it")}}, {"parts"}),
             true, [&window](const json& arguments) {
                 const auto ids = IdsIn(arguments, "parts");
                 const auto wrong = std::ranges::find_if(ids, [&window](const auto& id) { return !core::FindNode(window.Project().model, id); });
                 if (wrong != ids.end()) {
                     return Failed("The model has no part with the ID \"" + *wrong + "\".");
                 }
                 window.SetFixtures({ids.begin(), ids.end()}, arguments.value("are_fixtures", true));
                 return ToolAnswer{true, Dump({{"fixtures", window.Project().model.fixtures}, {"to_fix", assistant::CheckInstruction(window.Project())}})};
             });
    make.Add("take_back", "Takes back the last change that you made with these tools. Works again for the one before.", ObjectWith(json::object()), true, [&window](const json&) {
        const auto problem = window.TakeBackAssistant();
        return problem.isEmpty() ? ToolAnswer{true, Dump(assistant::DescribeInstruction(window.Project()))} : Failed(problem.toStdString());
    });
}

} // namespace

std::vector<Tool> MakeAssistantTools(MainWindow& window, AssistantConnection& connection) {
    auto all = MakeAssistantFileTools(window, connection);
    ToolMaker make(window, connection);
    AddLooking(make, window);
    AddWriting(make, window);
    for (auto& tool : make.Take()) {
        all.push_back(std::move(tool));
    }
    return all;
}

} // namespace instructor::desktop
