#include "instructor/core/model.hpp"

#include <algorithm>
#include <set>

namespace instructor::core {

namespace {

constexpr std::size_t kMostNames = 10;

void Visit(const std::vector<Node>& nodes, const std::function<void(const Node&)>& visit) {
    for (const auto& node : nodes) {
        visit(node);
        Visit(node.children, visit);
    }
}

/// "/" separates the levels of an ID, so it cannot be part of a name in it.
std::string NameForId(const std::string& name) {
    std::string out = name.empty() ? "Part" : name;
    std::replace(out.begin(), out.end(), '/', '_');
    return out;
}

void AssignIds(std::vector<Node>& nodes, const std::string& parent) {
    std::set<std::string> taken;
    for (auto& node : nodes) {
        const std::string name = NameForId(node.name);
        std::string free = name;
        for (int number = 2; !taken.insert(free).second; ++number) {
            free = name + "#" + std::to_string(number);
        }
        node.id = parent + free;
        AssignIds(node.children, node.id + "/");
    }
}

} // namespace

std::string NotShownNames(const Model& model) {
    const auto& names = model.notShown;
    std::string text;
    for (std::size_t i = 0; i < names.size() && i < kMostNames; ++i) {
        text += (i > 0 ? ", " : "") + names[i];
    }
    if (names.size() > kMostNames) {
        text += " and " + std::to_string(names.size() - kMostNames) + " more";
    }
    return text;
}

std::string NotShownText(const Model& model) {
    const auto names = NotShownNames(model);
    return names.empty() ? names : "Not in the 3D model: " + names + ". Look at the drawing before you go on.";
}

void ForEachNode(const Model& model, const std::function<void(const Node&)>& visit) {
    Visit(model.roots, visit);
}

std::vector<const Node*> PartsOf(const Model& model) {
    std::vector<const Node*> parts;
    ForEachNode(model, [&parts](const Node& node) {
        if (!node.shape.IsNull()) {
            parts.push_back(&node);
        }
    });
    return parts;
}

const Node* FindNode(const Model& model, std::string_view id) {
    const Node* found = nullptr;
    ForEachNode(model, [&](const Node& node) {
        if (!found && node.id == id) {
            found = &node;
        }
    });
    return found;
}

void AssignIdsFromNames(Model& model) {
    AssignIds(model.roots, {});
}

bool Rename(Model& model, const std::string& id, const std::string& name) {
    auto* node = const_cast<Node*>(FindNode(model, id)); // `model` itself is not const.
    if (!node || name.empty()) {
        return false;
    }
    node->name = name;
    model.chosenNames[id] = name;
    return true;
}

} // namespace instructor::core
