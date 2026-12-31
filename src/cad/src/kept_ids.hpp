#pragma once

#include "instructor/core/model.hpp"

namespace instructor::cad {

/// The IDs in STEP and mesh files are made from names, so a part with another name would be another part, and the steps
/// would lose it. This gives the nodes of `now` the IDs that they have in `before`, the same model at an earlier time.
/// A part is the same one when it has the same shape in the same place. Otherwise its name decides, and for a part that
/// was called after a mirror or a pattern, the place that it takes up. Not for SPARK files, which have lasting IDs.
void KeepIds(const core::Model& before, core::Model& now);

} // namespace instructor::cad
