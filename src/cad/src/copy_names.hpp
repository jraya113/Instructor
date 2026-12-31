#pragma once

#include "instructor/core/model.hpp"

#include <string>

namespace instructor::cad {

/// Spark3D exports a mirrored part to STEP as "Mirror1", and all copies of a pattern with the name of the pattern. This
/// gives them the name of the part that has the same shape, such as "Bracket (mirrored)" or "Screw:2". Names without
/// such a part stay. The IDs stay too, so call it after they were made from the names in the file.
void NameCopies(core::Model& model);

/// True for names such as "Mirror1", "Pattern 2" and "PatternCircular3".
[[nodiscard]] bool IsNameOfFeature(const std::string& name);

} // namespace instructor::cad
