#include "copy_names.hpp"

#include "instructor/core/model_changes.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <set>
#include <string>
#include <string_view>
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

/// The name of the parts with this shape. Empty when none has it, or parts with different names do.
std::string NameOfShape(const Node& copy, const std::vector<Original>& originals) {
    const auto area = KernelAdapter::ComputeSurfaceArea(copy.shape);
    std::string name;
    for (const auto& each : originals) {
        const bool canBe = area && std::abs(each.area - area.value) <= 1.0e-5 * area.value; // Fast, and rules out nearly all
        if (!canBe || each.name == name || !core::HaveSameShape(each.node->shape, copy.shape)) {
            continue;
        }
        if (!name.empty()) {
            return {};
        }
        name = each.name;
    }
    return name;
}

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
    for (auto* part : parts) {
        const auto made = MadeBy(part->name);
        auto name = made == Made::Itself ? std::string() : NameOfShape(*part, originals);
        if (name.empty()) {
            continue;
        }
        name += made == Made::Mirrored ? " (mirrored)" : "";
        std::string wanted = name;
        for (int number = 2; used.contains(wanted); ++number) {
            wanted = name + ":" + std::to_string(number);
        }
        used.insert(wanted);
        part->name = wanted;
    }
}

} // namespace instructor::cad
