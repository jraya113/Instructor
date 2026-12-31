#pragma once

#include "instructor/core/flexible.hpp"
#include "instructor/core/result.hpp"
#include "instructor/flexible/mesh.hpp"

#include <optional>

namespace instructor::flexible {

/// How a part can bend, with the line through it, from its triangles alone. Without `kind`, it takes the one that
/// fits best, but never a plug. `across` is for a sheet; without it, that is the axis of the model along which the sheet is straight.
/// For a plug, `across` is its axis, see SuggestPlug. Fails when no line fits.
[[nodiscard]] core::Result<core::FlexiblePart> SuggestFlexible(const Mesh& mesh, std::optional<core::FlexibleKind> kind = std::nullopt,
                                                               const std::optional<core::Vec3>& across = std::nullopt);

/// The thickness of a sheet, or about the diameter of a cable or a cord. For a hose, that is the outer one.
[[nodiscard]] double ThicknessOf(const Mesh& mesh, const core::FlexiblePart& part);

} // namespace instructor::flexible
