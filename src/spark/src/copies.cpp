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
    int highest = 0;
    for (const auto& node : nodes) {
        if (const auto [other, number] = NameAndNumber(node.name); other == name) {
            highest = std::max(highest, number);
        }
    }
    return highest == 0 ? name : name + ":" + std::to_string(highest + 1);
}

} // namespace instructor::spark
