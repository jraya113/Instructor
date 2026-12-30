#pragma once

#include "spark3d/kernel/kernel_types.hpp"

namespace instructor::core {

/// A value, or a sentence for the user that says why there is none. Spark3D's own type, so that
/// results pass between both without conversion.
template <typename T>
using Result = spark3d::kernel::Result<T>;

} // namespace instructor::core
