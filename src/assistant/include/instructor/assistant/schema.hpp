#pragma once

#include <nlohmann/json.hpp>

#include <string>

namespace instructor::assistant {

// Short ways to write the JSON schemas of tools
[[nodiscard]] nlohmann::json Property(const char* type, const char* description);
[[nodiscard]] nlohmann::json OneOf(nlohmann::json values, const char* description);
[[nodiscard]] nlohmann::json ListOf(nlohmann::json items, const char* description);
[[nodiscard]] nlohmann::json ObjectWith(nlohmann::json properties, nlohmann::json required = nlohmann::json::array());

/// Checks a value against the parts of JSON schema that the tools use. Gives why it does not fit, or an empty text.
[[nodiscard]] std::string CheckAgainst(const nlohmann::json& schema, const nlohmann::json& value, const std::string& where);

} // namespace instructor::assistant
