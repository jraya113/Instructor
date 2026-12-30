#include "instructor/media/wav.hpp"

#include <limits>

namespace instructor::media {

namespace {

constexpr std::uint32_t kHeaderSize = 44; // With the 8 bytes that the size in the header leaves out
constexpr int kBytesPerSample = 2;

/// WAV files put the lowest byte first.
void Append(std::string& out, std::uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) {
        out += static_cast<char>((value >> (8 * i)) & 0xffU);
    }
}

} // namespace

core::Result<std::string> MakeWav(std::span<const std::int16_t> samples, int samplesPerSecond, int channels) {
    using Out = core::Result<std::string>;
    if (samples.empty() || samplesPerSecond <= 0 || channels <= 0) {
        return Out::Failure("There is no sound in it.");
    }
    if (samples.size() > (std::numeric_limits<std::uint32_t>::max() - kHeaderSize) / kBytesPerSample) {
        return Out::Failure("The sound is too long for a WAV file.");
    }
    const auto size = static_cast<std::uint32_t>(samples.size() * kBytesPerSample);
    const auto frame = static_cast<std::uint32_t>(channels * kBytesPerSample);
    std::string out;
    out.reserve(kHeaderSize + size);
    out += "RIFF";
    Append(out, kHeaderSize - 8 + size, 4);
    out += "WAVEfmt ";
    Append(out, 16, 4); // The size of this part
    Append(out, 1, 2);  // Not compressed
    Append(out, static_cast<std::uint32_t>(channels), 2);
    Append(out, static_cast<std::uint32_t>(samplesPerSecond), 4);
    Append(out, static_cast<std::uint32_t>(samplesPerSecond) * frame, 4);
    Append(out, frame, 2);
    Append(out, 8 * kBytesPerSample, 2);
    out += "data";
    Append(out, size, 4);
    for (const auto sample : samples) {
        Append(out, static_cast<std::uint16_t>(sample), kBytesPerSample);
    }
    return Out::Success(std::move(out));
}

} // namespace instructor::media
