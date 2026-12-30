#pragma once

#include <QAudioFormat>
#include <QByteArrayView>

#include <cstdint>
#include <vector>

namespace instructor::shared {

/// Adds sound of any format that Qt gives, as 16 bits per sample. The channels stay as they are.
void AppendSamples(std::vector<std::int16_t>& samples, QByteArrayView sound, const QAudioFormat& format);

} // namespace instructor::shared
