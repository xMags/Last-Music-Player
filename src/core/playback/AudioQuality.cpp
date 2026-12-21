#include "core/playback/AudioQuality.h"

#include <QLocale>
#include <QStringList>

namespace lmp::core {

namespace {

constexpr int CdBitsPerSample = 16;
constexpr int HighestStandardRateHz = 48000;

[[nodiscard]] bool isLossless(platform::AudioCodec codec) noexcept
{
    return codec == platform::AudioCodec::Flac || codec == platform::AudioCodec::Alac
           || codec == platform::AudioCodec::Pcm;
}

[[nodiscard]] QString codecName(platform::AudioCodec codec)
{
    switch (codec) {
    case platform::AudioCodec::Aac: return QStringLiteral("AAC");
    case platform::AudioCodec::Mp3: return QStringLiteral("MP3");
    case platform::AudioCodec::Flac: return QStringLiteral("FLAC");
    case platform::AudioCodec::Alac: return QStringLiteral("ALAC");
    case platform::AudioCodec::Pcm: return QStringLiteral("PCM");
    case platform::AudioCodec::Opus: return QStringLiteral("Opus");
    case platform::AudioCodec::Vorbis: return QStringLiteral("Vorbis");
    case platform::AudioCodec::Other:
    case platform::AudioCodec::Unknown: break;
    }
    return {};
}

} // namespace

AudioQuality audioQualityOf(const platform::AudioFormat& format) noexcept
{
    if (!isLossless(format.codec)) {
        return AudioQuality::Standard;
    }
    if (format.bitsPerSample > CdBitsPerSample || format.sampleRateHz > HighestStandardRateHz) {
        return AudioQuality::HiResLossless;
    }
    return AudioQuality::Lossless;
}

QString audioFormatSummary(const platform::AudioFormat& format)
{
    QStringList parts;
    // Bit depth says something only for lossless audio; a compressed
    // stream's decoder output depth is not a property of the song.
    if (isLossless(format.codec) && format.bitsPerSample > 0) {
        parts.append(QStringLiteral("%1-bit").arg(format.bitsPerSample));
    }
    if (format.sampleRateHz > 0) {
        // 44100 is "44.1 kHz", 96000 is "96 kHz".
        const double khz = format.sampleRateHz / 1000.0;
        parts.append(QStringLiteral("%1 kHz").arg(QLocale::c().toString(khz, 'g', 4)));
    }
    if (!isLossless(format.codec) && format.bitrate > 0) {
        parts.append(QStringLiteral("%1 kbps").arg((format.bitrate + 500) / 1000));
    }
    const QString codec = codecName(format.codec);
    if (!codec.isEmpty()) {
        parts.append(codec);
    }
    return parts.join(QStringLiteral(" · "));
}

} // namespace lmp::core
