#include "instructor/assistant/model_report.hpp"

#include "instructor/core/fasteners.hpp"
#include "instructor/core/fixtures.hpp"

#include "spark3d/kernel/kernel_adapter.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <functional>
#include <regex>

namespace instructor::assistant {

namespace {

using nlohmann::json;
using spark3d::kernel::BoundingBox;

constexpr std::size_t kMostEntries = 300; // More would fill the memory of the AI program before it has written a step.
constexpr std::size_t kMostCenters = 40;

double Rounded(double value) {
    return std::round(value * 10.0) / 10.0 + 0.0; // Not "-0.0"
}

json SizeOf(const BoundingBox& box) {
    return {Rounded(box.SizeX()), Rounded(box.SizeY()), Rounded(box.SizeZ())};
}

json CenterOf(const BoundingBox& box) {
    return {Rounded((box.min.x + box.max.x) / 2.0), Rounded((box.min.y + box.max.y) / 2.0), Rounded((box.min.z + box.max.z) / 2.0)};
}

BoundingBox Around(const BoundingBox& a, const BoundingBox& b) {
    return {{std::min(a.min.x, b.min.x), std::min(a.min.y, b.min.y), std::min(a.min.z, b.min.z)},
            {std::max(a.max.x, b.max.x), std::max(a.max.y, b.max.y), std::max(a.max.z, b.max.z)}};
}

std::string LowerCase(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

/// Without the number that CAD programs give to each copy: "Screw:2" in Spark3D and Inventor, "Screw<2>" in Alibre
std::string WithoutCopyNumber(const std::string& name) {
    static const std::regex kCopy(R"((:\d+|<\d+>|#\d+)$)");
    return std::regex_replace(name, kCopy, "");
}

std::size_t CountParts(const core::Node& node) {
    std::size_t count = node.shape.IsNull() ? 0 : 1;
    for (const auto& child : node.children) {
        count += CountParts(child);
    }
    return count;
}

int LevelsIn(const std::vector<core::Node>& nodes) {
    int deepest = 0;
    for (const auto& node : nodes) {
        deepest = std::max(deepest, 1 + LevelsIn(node.children));
    }
    return deepest;
}

/// Writes nodes that are beside each other. Equal ones that are not opened become one entry.
class Writer {
public:
    Writer(const core::Model& model, const PartBoxes& boxes) : model_(model), boxes_(boxes) {}

    json Write(const std::vector<const core::Node*>& nodes, int depth) {
        json list = json::array();
        std::map<std::string, std::size_t> places; // Of entries that equal nodes can join
        for (const auto* node : nodes) {
            const bool isFixture = core::IsFixture(model_, node->id);
            const bool isOpened = node->IsAssembly() && depth > 1 && !isFixture; // A fixture stays in one piece.
            const auto box = boxes_.Of(node->id);
            const auto size = box ? SizeOf(*box) : json();
            const auto name = WithoutCopyNumber(node->name);
            const auto count = CountParts(*node);
            const auto key = name + '\n' + size.dump(-1, ' ', false, json::error_handler_t::replace) + '\n' + std::to_string(count) + (node->IsAssembly() ? "a" : "p") + (isFixture ? "f" : "");
            if (const auto same = places.find(key); !isOpened && same != places.end()) {
                Join(list[same->second], node->id, box);
                continue;
            }
            json entry{{"name", isOpened ? node->name : name}, {"ids", {node->id}}};
            if (box) {
                entry["size"] = size;
                entry["centers"] = json::array({CenterOf(*box)});
            }
            if (isFixture) {
                entry["fixture"] = true;
            } else if (node->IsAssembly()) {
                entry["parts"] = count;
            } else if (core::IsFastenerName(node->name)) {
                entry["fastener"] = true;
            }
            if (isOpened) {
                entry["contains"] = Write(Pointers(node->children), depth - 1);
            } else {
                places[key] = list.size();
                if (node->IsAssembly() && !isFixture) {
                    entry["opened"] = false;
                }
            }
            list.push_back(std::move(entry));
            ++entries_;
        }
        return list;
    }

    static std::vector<const core::Node*> Pointers(const std::vector<core::Node>& nodes) {
        std::vector<const core::Node*> all;
        for (const auto& node : nodes) {
            all.push_back(&node);
        }
        return all;
    }

    [[nodiscard]] std::size_t Entries() const { return entries_; }

private:
    static void Join(json& entry, const std::string& id, const std::optional<BoundingBox>& box) {
        entry["ids"].push_back(id);
        if (box && entry["centers"].size() < kMostCenters) {
            entry["centers"].push_back(CenterOf(*box));
        }
    }

    const core::Model& model_;
    const PartBoxes& boxes_;
    std::size_t entries_ = 0;
};

const char* NameOf(core::NoteKind kind) {
    switch (kind) {
    case core::NoteKind::Info:
        return "info";
    case core::NoteKind::Caution:
        return "caution";
    case core::NoteKind::Warning:
        return "warning";
    case core::NoteKind::Check:
        return "check";
    }
    return "info";
}

std::string SideOf(const core::Direction& direction) {
    if (direction == core::Direction{}) {
        return "still";
    }
    const std::array<std::pair<double, const char*>, 6> sides{{{direction.z, "above"}, {-direction.z, "below"}, {-direction.y, "front"},
                                                               {direction.y, "back"}, {direction.x, "right"}, {-direction.x, "left"}}};
    return std::ranges::max_element(sides, {}, &std::pair<double, const char*>::first)->second;
}

json DescribeNotes(const core::Step& step) {
    json notes = json::array();
    for (const auto& note : step.notes) {
        json each{{"kind", NameOf(note.kind)}, {"text", note.question ? note.question->text : note.text}};
        if (note.question) {
            each["asks_operator"] = true; // For an answer, such as a measurement. Only people can change it.
        }
        notes.push_back(std::move(each));
    }
    return notes;
}

} // namespace

PartBoxes::PartBoxes(const core::Model& model) {
    for (const auto* part : core::PartsOf(model)) {
        parts_.emplace_back(part->id, part->shape);
        if (const auto box = spark3d::kernel::KernelAdapter::ComputeBoundingBox(part->shape)) {
            boxes_[part->id] = box.value;
        }
    }
    const std::function<std::optional<BoundingBox>(const core::Node&)> add = [&](const core::Node& node) {
        std::optional<BoundingBox> all;
        if (const auto own = boxes_.find(node.id); own != boxes_.end()) {
            all = own->second;
        }
        for (const auto& child : node.children) {
            if (const auto box = add(child)) {
                all = all ? Around(*all, *box) : *box;
            }
        }
        if (all) {
            boxes_[node.id] = *all;
        }
        return all;
    };
    for (const auto& root : model.roots) {
        add(root);
    }
}

std::optional<BoundingBox> PartBoxes::Of(const std::string& id) const {
    const auto found = boxes_.find(id);
    return found == boxes_.end() ? std::nullopt : std::optional(found->second);
}

bool PartBoxes::Fit(const core::Model& model) const {
    return std::ranges::equal(core::PartsOf(model), parts_, [](const auto* part, const auto& known) { return part->id == known.first && part->shape == known.second; });
}

core::Result<json> DescribeParts(const core::Project& project, const PartsWanted& wanted, const PartBoxes& boxes) {
    using Out = core::Result<json>;
    const auto& model = project.model;
    const auto* inside = wanted.in.empty() ? nullptr : core::FindNode(model, wanted.in);
    if (!wanted.in.empty() && !inside) {
        return Out::Failure("There is no assembly with the ID " + wanted.in + ". list_parts without \"in\" shows the IDs.");
    }
    const auto& nodes = inside ? inside->children : model.roots;
    json out{{"model", model.name}, {"length_unit", "mm"}};
    if (!wanted.search.empty()) {
        std::vector<const core::Node*> found;
        const auto text = LowerCase(wanted.search);
        for (const auto* part : core::PartsOf(model)) {
            if ((!inside || core::IsInNode(part->id, wanted.in)) && LowerCase(part->name).find(text) != std::string::npos) {
                found.push_back(part);
            }
        }
        out["found"] = Writer(model, boxes).Write(found, 1);
        return Out::Success(std::move(out));
    }
    const int levels = std::max(1, LevelsIn(nodes));
    for (int depth = std::clamp(wanted.depth.value_or(levels), 1, levels);; --depth) {
        Writer writer(model, boxes);
        auto tree = writer.Write(Writer::Pointers(nodes), depth);
        if (depth == 1 || wanted.depth || writer.Entries() <= kMostEntries) {
            out["contains"] = std::move(tree);
            if (depth < levels) {
                out["remark"] = "Assemblies with \"opened\": false have more in them. Call list_parts with \"in\" to see it.";
            }
            break;
        }
    }
    if (!inside) {
        out["parts"] = core::PartsOf(model).size();
        if (const auto missing = core::NotShownText(model); !missing.empty()) {
            out["missing"] = missing;
        }
    }
    return Out::Success(std::move(out));
}

json DescribeStep(const core::Project& project, std::size_t position) {
    const auto& step = project.steps.at(position);
    json out{{"id", step.id}, {"number", position + 1}, {"title", step.title}, {"text", step.text}, {"parts", step.parts}};
    out["tools"] = json::array();
    for (const auto& tool : step.tools) {
        out["tools"].push_back({{"name", tool.name}, {"setting", tool.setting}, {"count", tool.count}});
    }
    out["fasteners"] = json::array();
    for (const auto& fastener : step.fasteners) {
        out["fasteners"].push_back({{"name", fastener.name}, {"size", fastener.size}, {"torque", fastener.torque}, {"count", fastener.count}});
    }
    out["notes"] = DescribeNotes(step);
    out["comes_from"] = json::array();
    for (const auto& [part, direction] : step.arrivals) {
        out["comes_from"].push_back({{"part", part}, {"side", SideOf(direction)}});
    }
    if (!step.hidden.empty()) {
        out["hidden"] = step.hidden;
    }
    if (!step.seeThrough.empty()) {
        out["see_through"] = step.seeThrough;
    }
    if (!step.attachments.empty()) {
        out["attachments"] = json::array();
        for (const auto& attachment : step.attachments) {
            out["attachments"].push_back({{"file", attachment.media}, {"caption", attachment.caption}});
        }
    }
    if (const auto where = project.WhereOf(step); !where.empty()) {
        out["station"] = where;
    }
    if (const auto* phase = project.PhaseOf(step)) {
        out["phase"] = phase->name;
    }
    return out;
}

json DescribeInstruction(const core::Project& project) {
    json steps = json::array();
    for (std::size_t i = 0; i < project.steps.size(); ++i) {
        steps.push_back(DescribeStep(project, i));
    }
    json out{{"title", project.title},
             {"model", project.model.name},
             {"parts_in_model", core::PartsOf(project.model).size()},
             {"fixtures", project.model.fixtures},
             {"steps", std::move(steps)}};
    for (const auto& phase : project.phases) {
        out["phases"].push_back(phase.name); // The person can have named some that have no steps yet.
    }
    return out;
}

} // namespace instructor::assistant
