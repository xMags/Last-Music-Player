#pragma once

#include <QMetaType>

namespace lmp::platform {

// The encodings the app tells apart. Anything the player names but the app
// has no use for is Other; Unknown when the player could not say.
enum class AudioCodec {
    Unknown,
    Aac,
    Mp3,
    Flac,
    Alac,
    Pcm,
    Opus,
    Vorbis,
    Ape,
    WavPack,
    Tta,
    Tak,
    Shorten,
    TrueHd,
    Dsd,
    Ac3,
    Dts,
    Musepack,
    Other,
};

// The audio a source decodes to, as the player reports it once the source is
// open. A value the player could not tell is 0.
struct AudioFormat {
    AudioCodec codec = AudioCodec::Unknown;
    int bitsPerSample = 0;
    int sampleRateHz = 0;
    int channels = 0;
    // Bits per second, as the source declares it.
    int bitrate = 0;

    friend bool operator==(const AudioFormat&, const AudioFormat&) = default;
};

} // namespace lmp::platform

Q_DECLARE_METATYPE(lmp::platform::AudioFormat)
