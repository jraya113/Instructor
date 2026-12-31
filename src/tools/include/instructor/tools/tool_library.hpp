#pragma once

#include "instructor/core/model.hpp"
#include "instructor/core/result.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace instructor::tools {

/// A kind of hand tool of the built-in library, in all its sizes.
struct ToolKind {
    std::string id;   // Stays the same in all versions, such as "hex_key"
    std::string name; // For people, such as "Hex key"
    std::vector<std::string> sizes;
    bool isSizeTheSetting = true; // False for a torque wrench, whose size is the range that it can be set to
};

/// All kinds, in the order in which people look for them.
[[nodiscard]] const std::vector<ToolKind>& ToolKinds();

/// One tool of the library
struct ToolChoice {
    std::string kind; // ToolKind::id
    std::string size;

    friend bool operator==(const ToolChoice&, const ToolChoice&) = default;
};

/// The tool that an author means with a name and a setting, such as "hex key" and "5 mm". For a torque wrench,
/// it is the smallest one that reaches the torque. Nothing when the library does not have it.
[[nodiscard]] std::optional<ToolChoice> FindTool(std::string_view name, std::string_view setting);

/// How a tool holds a hexagon
struct HexGrip {
    double flats = 0.0;      // Across flats, in millimeters
    bool goesInside = false; // True for a key or a bit, and false for a socket or a wrench
    bool isAtMiddle = false; // The origin of the tool is in the middle of the height of the nut, and not at its lower end.
};
/// Nothing for a tool that holds no hexagon, such as a hammer.
[[nodiscard]] std::optional<HexGrip> HexGripOf(const ToolChoice& tool);

/// The file name of its picture in src/tools/pictures, which instructor_tool_pictures makes
[[nodiscard]] std::string PictureFile(const ToolChoice& tool);

/// Makes the 3D model of a tool, in millimeters. The end that works is at the origin. A tool that turns has the
/// axis of the screw along Z and stands above the screw.
/// The models are our own designs. See docs/tools.md for what follows a standard.
[[nodiscard]] core::Result<core::Model> MakeTool(std::string_view kind, std::string_view size);

} // namespace instructor::tools
