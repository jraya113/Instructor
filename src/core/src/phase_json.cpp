#include "phase_json.hpp"

#include <nlohmann/json.hpp>

#include <string>

namespace instructor::core {

using nlohmann::json;

json PhasesToJson(const std::vector<Phase>& phases) {
    json all = json::array();
    for (const auto& phase : phases) {
        all.push_back({{"id", phase.id}, {"name", phase.name}});
    }
    return all;
}

std::vector<Phase> PhasesFrom(const json& all) {
    std::vector<Phase> phases;
    for (const auto& j : all) {
        phases.push_back({j.at("id").get<std::string>(), j.at("name").get<std::string>()});
    }
    return phases;
}

} // namespace instructor::core
