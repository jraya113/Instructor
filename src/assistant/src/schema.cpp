#include "instructor/assistant/schema.hpp"

#include <algorithm>
#include <utility>

namespace instructor::assistant {

using nlohmann::json;

json Property(const char* type, const char* description) {
    return {{"type", type}, {"description", description}};
}

json OneOf(json values, const char* description) {
    return {{"type", "string"}, {"enum", std::move(values)}, {"description", description}};
}

json ListOf(json items, const char* description) {
    return {{"type", "array"}, {"items", std::move(items)}, {"description", description}};
}

json ObjectWith(json properties, json required) {
    return {{"type", "object"}, {"properties", std::move(properties)}, {"required", std::move(required)}, {"additionalProperties", false}};
}

namespace {

bool HasType(const json& value, const std::string& type) {
    return (type == "string" && value.is_string()) || (type == "number" && value.is_number()) || (type == "integer" && value.is_number_integer()) ||
           (type == "boolean" && value.is_boolean()) || (type == "array" && value.is_array()) || (type == "object" && value.is_object());
}

std::string CheckObject(const json& schema, const json& value, const std::string& where) {
    for (const auto& name : schema.at("required")) {
        if (!value.contains(name.get<std::string>())) {
            return where + "." + name.get<std::string>() + " is missing";
        }
    }
    const auto& properties = schema.at("properties");
    for (const auto& [name, each] : value.items()) {
        const auto known = properties.find(name);
        if (known == properties.end()) {
            return where + " has no field \"" + name + "\""; // Otherwise a wrong name would be ignored without a word.
        }
        if (auto problem = CheckAgainst(*known, each, where + "." + name); !problem.empty()) {
            return problem;
        }
    }
    return {};
}

} // namespace

std::string CheckAgainst(const json& schema, const json& value, const std::string& where) {
    const auto type = schema.at("type").get<std::string>();
    if (!HasType(value, type)) {
        return where + " must have the type " + type;
    }
    if (const auto allowed = schema.find("enum"); allowed != schema.end() && std::ranges::find(*allowed, value) == allowed->end()) {
        return where + " must be one of " + allowed->dump();
    }
    if (const auto least = schema.find("minimum"); least != schema.end() && value < *least) {
        return where + " must be at least " + least->dump();
    }
    if (type == "array") {
        for (std::size_t i = 0; i < value.size(); ++i) {
            if (auto problem = CheckAgainst(schema.at("items"), value[i], where + "[" + std::to_string(i) + "]"); !problem.empty()) {
                return problem;
            }
        }
    }
    return type == "object" ? CheckObject(schema, value, where) : std::string();
}

} // namespace instructor::assistant
