#include "instructor/core/project_copy.hpp"

#include "spark3d/kernel/measure.hpp"

#include <new>
#include <utility>

namespace instructor::core {

namespace kernel = spark3d::kernel;

Result<Project> ProjectCopier::Copy(const Project& project) {
    using Out = Result<Project>;
    try {
        Project copy = project;
        copy.removedMedia.clear();
        KnownShapes now;
        if (const auto failed = CopyShapes(copy.model.roots, now); !failed.empty()) {
            return Out::Failure("The shape of " + failed + " cannot be copied.");
        }
        known_ = std::move(now); // Without the shapes that are gone
        return Out::Success(std::move(copy));
    } catch (const std::bad_alloc&) {
        return Out::Failure("There is not enough memory.");
    }
}

std::string ProjectCopier::CopyShapes(std::vector<Node>& nodes, KnownShapes& now) const {
    for (auto& node : nodes) {
        if (!node.shape.IsNull()) {
            const auto known = known_.find(node.id);
            if (known != known_.end() && known->second.original == node.shape) {
                now[node.id] = known->second;
            } else {
                auto copy = kernel::CopyForMeasuring({node.shape, kernel::MeasuredItem::Kind::Body, -1});
                if (!copy) {
                    return node.name.empty() ? node.id : node.name;
                }
                now[node.id] = {node.shape, std::move(copy.value.body)};
            }
            node.shape = now[node.id].copy;
        }
        if (auto failed = CopyShapes(node.children, now); !failed.empty()) {
            return failed;
        }
    }
    return {};
}

} // namespace instructor::core
