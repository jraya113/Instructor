#include "copies.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <utility>

namespace instructor::spark {

using core::Node;
using nlohmann::json;

namespace {

/// The name of a part without the number of the copy, as "Bolt" for "Bolt:2", and that number
std::pair<std::string, int> NameAndNumber(const std::string& name) {
    const auto colon = name.rfind(':');
    const auto digits = colon == std::string::npos ? std::string() : name.substr(colon + 1);
    if (digits.empty() || digits.size() > 6 || digits.find_first_not_of("0123456789") != std::string::npos) {
        return {name, 0};
    }
    return {name.substr(0, colon), std::stoi(digits)};
}

} // namespace

bool PlacesCopies(const json& feature) {
    return feature.at("type").get<std::string>().starts_with("Pattern") && !feature.value("targetBody", std::string()).empty() &&
           !feature.value("frames", json::array()).empty() && feature.value("skippedCopies", json::array()).empty();
}

std::string NameOfCopy(const std::vector<Node>& nodes, const Node& original) {
    const auto name = NameAndNumber(original.name).first;
    int highest = 1; // The original can be without a number.
    for (const auto& node : nodes) {
        if (const auto [other, number] = NameAndNumber(node.name); other == name) {
            highest = std::max(highest, number);
        }
    }
    return name + ":" + std::to_string(highest + 1);
}

bool IsNamedAfterPart(const json& features, const std::string& id, const std::string& name) {
    const auto feature = id.substr(0, id.rfind("_copy"));
    return NameAndNumber(name).second > 0 && std::ranges::none_of(features, [&](const json& each) {
        return each.value("id", std::string()) == feature && each.value("name", std::string()) == name;
    });
}

void NameMirrored(const json& features, const std::map<std::string, std::string>& chosen, std::vector<Node>& nodes) {
    for (const auto& feature : features) {
        if (feature.value("type", std::string()) != "Mirror") {
            continue;
        }
        const auto target = feature.value("targetBody", std::string());
        const auto original = std::ranges::find(nodes, target, &Node::id);
        if (target.empty() || original == nodes.end()) {
            continue;
        }
        const auto name = NameAndNumber(original->name).first + " (mirrored)";
        for (auto& node : nodes) {
            if (node.id.starts_with(feature.at("id").get<std::string>() + "_copy") && !chosen.contains(node.id) &&
                !IsNamedAfterPart(features, node.id, node.name)) {
                const bool isFirst = std::ranges::find(nodes, name, &Node::name) == nodes.end();
                node.name = isFirst ? name : NameOfCopy(nodes, {{}, name, {}, {}, {}});
            }
        }
    }
}

} // namespace instructor::spark
