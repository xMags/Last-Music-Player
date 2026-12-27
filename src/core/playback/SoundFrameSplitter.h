#pragma once

#include "platform/AudioFormat.h"

#include <QByteArray>
#include <QList>

namespace lmp::core {

// The smallest piece of an MP3 or AAC (ADTS) stream that can be decoded.
struct SoundFrame {
    QByteArray bytes;
    platform::AudioCodec codec = platform::AudioCodec::Unknown;
    int sampleRateHz = 0;
    int channels = 0;
    int samples = 0;

    [[nodiscard]] double seconds() const { return static_cast<double>(samples) / sampleRateHz; }
    [[nodiscard]] bool soundsLike(const SoundFrame& other) const
    {
        return codec == other.codec && sampleRateHz == other.sampleRateHz && channels == other.channels;
    }
};

// Cuts a stream into its frames as it arrives. A stream may be joined anywhere,
// so whatever stands before the first whole frame, or between two, is dropped.
class SoundFrameSplitter {
public:
    // The frames that are whole now.
    [[nodiscard]] QList<SoundFrame> split(const QByteArray& arrived);

private:
    [[nodiscard]] bool isProven(const SoundFrame& frame, qsizetype nextPosition) const;

    QByteArray m_rest;
    // What the last frame was; without bytes. Unknown while out of step.
    SoundFrame m_last;
};

} // namespace lmp::core
