#include "flexible_json.hpp"

#include <stdexcept>
#include <string>
#include <utility>

namespace instructor::core {

namespace {

using nlohmann::json;

// These names are in saved files. Add new ones, but never change one.
constexpr std::array kKinds{std::pair{FlexibleKind::Cable, "cable"}, std::pair{FlexibleKind::Sheet, "sheet"}, std::pair{FlexibleKind::Seal, "seal"},
                            std::pair{FlexibleKind::Plug, "plug"}};

std::optional<Point> PointIn(const json& j, const char* name) {
    const auto found = j.find(name);
    return found == j.end() ? std::nullopt : std::optional(found->get<Point>());
}

} // namespace

json FlexiblePartToJson(const FlexiblePart& part) {
    json j{{"line", part.line}};
    for (const auto& [kind, name] : kKinds) {
        if (kind == part.kind) {
            j["kind"] = name;
        }
    }
    if (part.across) {
        j["across"] = *part.across;
    }
    if (part.up) {
        j["up"] = *part.up;
    }
    if (part.closed) {
        j["closed"] = true;
    }
    if (part.smallestRadius > 0.0) {
        j["smallestRadius"] = part.smallestRadius;
    }
    if (part.neck) {
        j["neck"] = {{"from", part.neck->from}, {"to", part.neck->to}, {"diameter", part.neck->diameter}};
    }
    if (part.drawn) {
        j["drawn"] = {{"route", part.drawn->route}, {"diameter", part.drawn->diameter}};
    }
    if (!part.carries.empty()) {
        j["carries"] = part.carries;
    }
    return j;
}

FlexiblePart FlexiblePartFrom(const json& j) {
    FlexiblePart part;
    const auto kind = j.at("kind").get<std::string>();
    bool isKnown = false;
    for (const auto& [value, name] : kKinds) {
        if (kind == name) {
            part.kind = value;
            isKnown = true;
        }
    }
    part.line = j.at("line").get<std::vector<Point>>();
    if (!isKnown || part.line.size() < 2) {
        throw std::runtime_error("A flexible part cannot be read");
    }
    part.across = PointIn(j, "across");
    part.up = PointIn(j, "up");
    part.closed = j.value("closed", false);
    part.smallestRadius = j.value("smallestRadius", 0.0);
    if (const auto neck = j.find("neck"); neck != j.end()) {
        part.neck = Neck{neck->at("from").get<double>(), neck->at("to").get<double>(), neck->at("diameter").get<double>()};
        if (!(part.neck->diameter > 0.0) || !(part.neck->from <= part.neck->to)) {
            throw std::runtime_error("The neck of a plug cannot be read");
        }
    }
    if (const auto drawn = j.find("drawn"); drawn != j.end()) {
        part.drawn = DrawnCable{drawn->at("route").get<std::vector<Point>>(), drawn->at("diameter").get<double>()};
        if (part.drawn->route.size() < 2 || !(part.drawn->diameter > 0.0)) {
            throw std::runtime_error("A drawn cable cannot be read");
        }
    }
    part.carries = j.value("carries", std::map<std::string, double>());
    return part;
}

json PartShapeToJson(const PartShape& shape) {
    json j = json::object();
    if (!shape.name.empty()) {
        j["name"] = shape.name;
    }
    if (shape.installed) {
        j["installed"] = true;
    } else {
        j["points"] = shape.points;
        if (shape.up) {
            j["up"] = *shape.up;
        }
    }
    if (shape.squeeze != 1.0) {
        j["squeeze"] = shape.squeeze;
    }
    if (shape.stretch != 1.0) {
        j["stretch"] = shape.stretch;
    }
    if (shape.held != 0.0) {
        j["held"] = shape.held;
    }
    return j;
}

PartShape PartShapeFrom(const json& j) {
    PartShape shape;
    shape.name = j.value("name", std::string());
    shape.installed = j.value("installed", false);
    if (!shape.installed) {
        shape.points = j.at("points").get<std::vector<Point>>();
        shape.up = PointIn(j, "up");
    }
    shape.squeeze = j.value("squeeze", 1.0);
    shape.stretch = j.value("stretch", 1.0);
    shape.held = j.value("held", 0.0);
    if (!(shape.squeeze > 0.0) || !(shape.stretch > 0.0)) {
        throw std::runtime_error("A shape cannot be read");
    }
    return shape;
}

} // namespace instructor::core
