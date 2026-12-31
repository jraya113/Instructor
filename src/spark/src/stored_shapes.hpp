#pragma once

#include "documents.hpp"
#include "instructor/core/model.hpp"
#include "spark3d/kernel/kernel_types.hpp"

#include <nlohmann/json_fwd.hpp>

#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace instructor::spark {

struct StoredBody {
    std::string id;
    std::string name;
    core::Shape shape;             // Null for a copy
    std::string copyOf;            // The ID of a body in the assembly. Empty for a body with a shape of its own
    spark3d::kernel::Plane3 place; // Of a copy: where the origin and the axes of the model go
};

/// The finished bodies in a file. See "The finished bodies" in FILE_FORMAT.md.
struct StoredShapes {
    std::vector<StoredBody> bodies;
    /// Only in assemblies: the checksum of each part that the bodies were made from. `bodies` then has only those that the
    /// files of the parts do not have. Without it, `bodies` are all there are.
    std::optional<std::map<std::string, std::string>> parts;
    std::set<std::string> removed; // Bodies of parts that the assembly used up

    /// True when the body looks different than in the file of its part, or is gone.
    [[nodiscard]] bool Changes(std::string_view body) const;
};

/// Nothing when the document has none, or when they are damaged or belong to other features. Does not look at `parts`.
[[nodiscard]] std::optional<StoredShapes> ReadStoredShapes(const Document& document);

[[nodiscard]] spark3d::kernel::Plane3 PlaceFrom(const nlohmann::json& place);

} // namespace instructor::spark
