#include "copy_names.hpp"

#include "instructor/core/model_changes.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"
#include "spark3d/kernel/measure.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace instructor::cad {

namespace {

using core::Node;
using spark3d::kernel::KernelAdapter;

enum class Made { Itself, Mirrored, Copied };

/// By which feature a part got its name, if by any: "Mirror2", "Pattern1", "CircularPattern 3"
Made MadeBy(const std::string& name) {
    std::string word; // Without spaces and the number
    for (const char c : name) {
        if (std::isalpha(static_cast<unsigned char>(c)) != 0) {
            word.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        } else if (std::isdigit(static_cast<unsigned char>(c)) == 0 && c != ' ' && c != '_') {
            return Made::Itself;
        }
    }
    static const std::set<std::string_view> kPatterns{"pattern",         "patternrectangular", "patterncircular", "patternlinear", "patternpath",
                                                     "rectangularpattern", "circularpattern",  "linearpattern",   "pathpattern"};
    return word == "mirror" ? Made::Mirrored : kPatterns.contains(word) ? Made::Copied : Made::Itself;
}

void AddParts(std::vector<Node>& nodes, std::vector<Node*>& parts) {
    for (auto& node : nodes) {
        if (!node.shape.IsNull()) {
            parts.push_back(&node);
        }
        AddParts(node.children, parts);
    }
}

/// "Screw" for "Screw:2"
std::string WithoutNumber(const std::string& name) {
    const auto colon = name.rfind(':');
    const bool numbered = colon != std::string::npos && colon + 1 < name.size() &&
                          std::all_of(name.begin() + static_cast<std::ptrdiff_t>(colon) + 1, name.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
    return numbered ? name.substr(0, colon) : name;
}

struct Original {
    std::string name;
    double area;
    const Node* node;
};

bool HasArea(const Original& each, double area) {
    return std::abs(each.area - area) <= 1.0e-5 * area; // Fast, and rules out nearly all
}

/// The names of the parts with this shape, each once
std::vector<std::string> NamesOfShape(const Node& copy, double area, const std::vector<Original>& originals) {
    std::vector<std::string> names;
    for (const auto& each : originals) {
        if (HasArea(each, area) && std::ranges::find(names, each.name) == names.end() && core::HaveSameShape(each.node->shape, copy.shape)) {
            names.push_back(each.name);
        }
    }
    return names;
}

/// The plane of a mirror. A model often has one for all that is mirrored in it.
struct Mirror {
    core::Vec3 normal; // Of length 1
    double offset;     // From the origin, along the normal
};

double Along(const core::Vec3& a, const core::Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

/// The place of a part. Nothing for meshes that are not closed.
std::optional<core::Vec3> CenterOf(const Node& part) {
    const auto mass = spark3d::kernel::MeasureMass(part.shape);
    return mass ? std::optional(mass.value.center) : std::nullopt;
}

std::optional<Mirror> MirrorBetween(const core::Vec3& a, const core::Vec3& b) {
    const core::Vec3 way{b.x - a.x, b.y - a.y, b.z - a.z};
    const double length = std::sqrt(Along(way, way));
    if (length < 1.0) { // Millimeters. Too close to tell the direction well
        return std::nullopt;
    }
    const core::Vec3 normal{way.x / length, way.y / length, way.z / length};
    return Mirror{normal, (Along(normal, a) + Along(normal, b)) / 2.0};
}

bool IsMirrored(const Mirror& mirror, const core::Vec3& from, const core::Vec3& to) {
    constexpr double kNear = 0.01; // Millimeters
    const double way = 2.0 * (mirror.offset - Along(mirror.normal, from));
    return std::hypot(from.x + way * mirror.normal.x - to.x, from.y + way * mirror.normal.y - to.y, from.z + way * mirror.normal.z - to.z) <= kNear;
}

/// A mirrored part that looks the same as parts with different names
struct Unclear {
    Node* part;
    double area;
    std::vector<std::string> names;
};

/// Which of the names it is, by the places of the parts. Empty when they do not tell either.
std::string NameByPlace(const Unclear& copy, const std::vector<Original>& originals, const std::vector<Mirror>& mirrors) {
    const auto place = CenterOf(*copy.part);
    std::set<std::string> names;
    for (const auto& each : originals) {
        if (!place || !HasArea(each, copy.area) || std::ranges::find(copy.names, each.name) == copy.names.end()) {
            continue;
        }
        const auto from = CenterOf(*each.node);
        if (from && std::ranges::any_of(mirrors, [&](const Mirror& mirror) { return IsMirrored(mirror, *from, *place); })) {
            names.insert(each.name);
        }
    }
    return names.size() == 1 ? *names.begin() : std::string();
}

/// The mirror that made this copy, when only one part has the name
std::optional<Mirror> MirrorOf(const Node& copy, const std::string& name, const std::vector<Original>& originals) {
    const auto isIt = [&name](const Original& each) { return each.name == name; };
    if (std::ranges::count_if(originals, isIt) != 1) {
        return std::nullopt;
    }
    const auto from = CenterOf(*std::ranges::find_if(originals, isIt)->node);
    const auto to = CenterOf(copy);
    return from && to ? MirrorBetween(*from, *to) : std::nullopt;
}

void Rename(Node& part, std::string name, std::set<std::string>& used) {
    std::string wanted = name;
    for (int number = 2; used.contains(wanted); ++number) {
        wanted = name + ":" + std::to_string(number);
    }
    used.insert(wanted);
    part.name = std::move(wanted);
}

constexpr const char* kMirrored = " (mirrored)";

} // namespace

bool IsNameOfFeature(const std::string& name) { return MadeBy(name) != Made::Itself; }

void NameCopies(core::Model& model) {
    std::vector<Node*> parts;
    AddParts(model.roots, parts);
    if (std::ranges::none_of(parts, [](const Node* part) { return MadeBy(part->name) != Made::Itself; })) {
        return;
    }
    std::vector<Original> originals;
    std::set<std::string> used;
    for (const auto* part : parts) {
        used.insert({part->name, WithoutNumber(part->name)}); // The one after "Screw:1" is "Screw:2".
        if (const auto area = KernelAdapter::ComputeSurfaceArea(part->shape); area && MadeBy(part->name) == Made::Itself) {
            originals.push_back({WithoutNumber(part->name), area.value, part});
        }
    }
    std::vector<Mirror> mirrors;
    std::vector<Unclear> unclear;
    for (auto* part : parts) {
        const auto made = MadeBy(part->name);
        const auto area = made == Made::Itself ? 0.0 : KernelAdapter::ComputeSurfaceArea(part->shape).value;
        auto names = area > 0.0 ? NamesOfShape(*part, area, originals) : std::vector<std::string>();
        if (names.size() > 1 && made == Made::Mirrored) {
            unclear.push_back({part, area, std::move(names)});
        } else if (names.size() == 1) {
            if (const auto mirror = made == Made::Mirrored ? MirrorOf(*part, names[0], originals) : std::nullopt) {
                mirrors.push_back(*mirror);
            }
            Rename(*part, names[0] + (made == Made::Mirrored ? kMirrored : ""), used);
        }
    }
    for (const auto& copy : unclear) {
        if (const auto name = NameByPlace(copy, originals, mirrors); !name.empty()) {
            Rename(*copy.part, name + kMirrored, used);
        }
    }
}

} // namespace instructor::cad
