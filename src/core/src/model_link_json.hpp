#pragma once

#include "instructor/core/model.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <string_view>

namespace instructor::core {

/// The JSON text of a project, in its file
inline constexpr std::string_view kProjectEntry = "project.json";

/// `model.source` for a project that is saved at `project`. Null without a link.
[[nodiscard]] nlohmann::json SourceToJson(const std::optional<ModelSource>& source, const std::filesystem::path& project);
/// Nothing when it cannot be read. The instruction is worth more than the link.
[[nodiscard]] std::optional<ModelSource> SourceFrom(const nlohmann::json& j, const std::filesystem::path& project);

} // namespace instructor::core
