#pragma once

#include <string_view>

namespace instructor::core {

/// The version of the program, such as "0.1.0".
[[nodiscard]] std::string_view Version();

} // namespace instructor::core
