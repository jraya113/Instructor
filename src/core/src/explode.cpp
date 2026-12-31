#include "instructor/core/explode.hpp"

#include "instructor/core/fixtures.hpp"
#include "spark3d/assembly/explode.hpp"
#include "spark3d/kernel/kernel_adapter.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

namespace instructor::core {

namespace {

constexpr double kGap = 0.15; // Of the size of the whole model, as in Spark3D

using Box = spark3d::kernel::BoundingBox;

Box Around(const Box& a, const Box& b) {
    return {{std::min(a.min.x, b.min.x), std::min(a.min.y, b.min.y), std::min(a.min.z, b.min.z)},
            {std::max(a.max.x, b.max.x), std::max(a.max.y, b.max.y), std::max(a.max.z, b.max.z)}};
}

} // namespace

std::map<std::string, Vec3> FullyExploded(const Model& model) {
    std::vector<spark3d::assembly::ExplodedPart> parts;
    std::vector<std::string> ids;
    std::optional<Box> all;
    std::optional<Box> fixtures; // Around all of them
    for (const auto* node : PartsOf(model)) {
        const auto box = spark3d::kernel::KernelAdapter::ComputeBoundingBox(node->shape);
        if (!box) {
            continue; // Without a size, nothing can be drawn either.
        }
        const auto& b = box.value;
        all = all ? Around(*all, b) : b;
        if (IsFixture(model, node->id)) {
            fixtures = fixtures ? Around(*fixtures, b) : b;
            continue; // It stays where it is, in one piece.
        }
        spark3d::assembly::ExplodedPart part;
        part.box = b;
        parts.push_back(part);
        ids.push_back(node->id);
    }
    if (fixtures) { // Without an ID, so behind those that have one
        spark3d::assembly::ExplodedPart part;
        part.box = *fixtures;
        part.base = true;
        parts.push_back(part);
    }
    std::map<std::string, Vec3> moves;
    if (parts.size() < 2) {
        return moves;
    }
    const auto apart = spark3d::assembly::Explode(parts, kGap * std::max({all->SizeX(), all->SizeY(), all->SizeZ()}));
    for (std::size_t i = 0; i < ids.size(); ++i) {
        moves[ids[i]] = apart[i];
    }
    return moves;
}

} // namespace instructor::core
