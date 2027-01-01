#pragma once

#include "instructor/core/project.hpp"
#include "instructor/core/result.hpp"

#include <map>
#include <string>

namespace instructor::core {

/// Makes copies of a project that another thread can save while the author goes on. The 3D view changes the shapes that it
/// shows, so the copies get shapes of their own. Copying these takes the longest, so each one is only copied again after it
/// has changed. All copies share them: only one thread at a time may use the copies.
class ProjectCopier {
public:
    /// Fails when there is not enough memory, or when a shape cannot be copied.
    [[nodiscard]] Result<Project> Copy(const Project& project);

private:
    struct Known {
        Shape original; // Also keeps it alive, so that no other shape can be taken for it
        Shape copy;
    };
    using KnownShapes = std::map<std::string, Known>; // By the IDs of their nodes

    /// Gives the name of a part that cannot be copied, or nothing.
    [[nodiscard]] std::string CopyShapes(std::vector<Node>& nodes, KnownShapes& now) const;

    KnownShapes known_; // From the last copy
};

} // namespace instructor::core
