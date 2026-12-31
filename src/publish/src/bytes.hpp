#pragma once

#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string>

namespace instructor::publish {

/// Adds a number to the bytes that browsers read. The lowest byte comes first, as they expect.
template <std::integral Number>
void Append(std::string& bytes, Number value) {
    for (std::size_t i = 0; i < sizeof(Number); ++i) {
        bytes += static_cast<char>(static_cast<std::uint32_t>(value) >> (8 * i) & 0xffU);
    }
}

inline void Append(std::string& bytes, float value) {
    Append(bytes, std::bit_cast<std::uint32_t>(value));
}

} // namespace instructor::publish
