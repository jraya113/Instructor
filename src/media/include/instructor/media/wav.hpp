#pragma once

#include "instructor/core/result.hpp"

#include <cstdint>
#include <span>
#include <string>

namespace instructor::media {

/// The bytes of a WAV file with 16 bits per sample. With two channels, left and right take turns.
[[nodiscard]] core::Result<std::string> MakeWav(std::span<const std::int16_t> samples, int samplesPerSecond, int channels);

} // namespace instructor::media
