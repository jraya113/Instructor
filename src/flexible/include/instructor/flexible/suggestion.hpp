#pragma once

#include "instructor/core/flexible.hpp"
#include "instructor/core/result.hpp"
#include "instructor/flexible/mesh.hpp"

#include <optional>

namespace instructor::flexible {

/// How a part can bend, with the line through it, from its triangles alone. Without `kind`, it takes the one that
/// fits best. `across` is for a sheet; without it, that is the axis of the model along which the sheet is straight.
/// Fails when no line fits.
[[nodiscard]] core::Result<core::FlexiblePart> SuggestFlexible(const Mesh& mesh, std::optional<core::FlexibleKind> kind = std::nullopt,
                                                               const std::optional<core::Vec3>& across = std::nullopt);

/// The thickness of a sheet. For a cable or a cord, that of a round one with as much material.
[[nodiscard]] double ThicknessOf(const Mesh& mesh, const core::FlexiblePart& part);

} // namespace instructor::flexible
