#include "instructor/viewer/explode.hpp"

#include "spark3d/assembly/explode.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace instructor::viewer {

namespace {

constexpr double kGap = 0.15; // Of the size of the whole model, as in Spark3D

} // namespace

std::map<std::string, core::Vec3> FullyExploded(const core::Model& model) {
    std::vector<spark3d::assembly::ExplodedPart> parts;
    std::vector<std::string> ids;
    spark3d::kernel::BoundingBox all;
    for (const auto* node : PartsOf(model)) {
        const auto box = spark3d::kernel::KernelAdapter::ComputeBoundingBox(node->shape);
        if (!box) {
            continue; // Without a size, nothing can be drawn either.
        }
        const auto& b = box.value;
        all = parts.empty() ? b
                            : spark3d::kernel::BoundingBox{
                                  {std::min(all.min.x, b.min.x), std::min(all.min.y, b.min.y), std::min(all.min.z, b.min.z)},
                                  {std::max(all.max.x, b.max.x), std::max(all.max.y, b.max.y), std::max(all.max.z, b.max.z)}};
        spark3d::assembly::ExplodedPart part;
        part.box = b;
        parts.push_back(part);
        ids.push_back(node->id);
    }
    std::map<std::string, core::Vec3> moves;
    if (parts.size() < 2) {
        return moves;
    }
    const auto apart = spark3d::assembly::Explode(parts, kGap * std::max({all.SizeX(), all.SizeY(), all.SizeZ()}));
    for (std::size_t i = 0; i < ids.size(); ++i) {
        moves[ids[i]] = apart[i];
    }
    return moves;
}

} // namespace instructor::viewer
