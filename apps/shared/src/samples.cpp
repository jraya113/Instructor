#include "samples.hpp"

#include <algorithm>
#include <cmath>

namespace instructor::shared {

void AppendSamples(std::vector<std::int16_t>& samples, QByteArrayView sound, const QAudioFormat& format) {
    constexpr float kLargest = 32767.0F;
    const int size = format.bytesPerSample();
    if (size <= 0) {
        return;
    }
    for (qsizetype at = 0; at + size <= sound.size(); at += size) {
        const float value = std::clamp(format.normalizedSampleValue(sound.data() + at), -1.0F, 1.0F);
        samples.push_back(static_cast<std::int16_t>(std::lround(value * kLargest)));
    }
}

} // namespace instructor::shared
