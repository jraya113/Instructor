#pragma once

#include <string_view>

namespace instructor::core {

/// The version of the program: year, month and build in that month, such as "2027.1.1". See docs/versions.md.
[[nodiscard]] std::string_view Version();

} // namespace instructor::core
