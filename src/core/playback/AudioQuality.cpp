#include "core/playback/AudioQuality.h"

#include <QLocale>
#include <QStringList>

namespace lmp::core {

namespace {

constexpr int CdBitsPerSample = 16;
constexpr int HighestStandardRateHz = 48000;

[[nodiscard]] bool isLossless(platform::AudioCodec codec) noexcept
{
    switch (codec) {
    case platform::AudioCodec::Flac:
    case platform::AudioCodec::Alac:
    case platform::AudioCodec::Pcm:
    case platform::AudioCodec::Ape:
    case platform::AudioCodec::WavPack:
    case platform::AudioCodec::Tta:
    case platform::AudioCodec::Tak:
    case platform::AudioCodec::Shorten:
    case platform::AudioCodec::TrueHd:
    case platform::AudioCodec::Dsd: return true;
    default: return false;
    }
}

// 44100 is "44.1 kHz", 96000 is "96 kHz", and 2822400, as DSD has it, "2.822 MHz".
[[nodiscard]] QString rateText(int sampleRateHz)
{
    const bool inMegahertz = sampleRateHz >= 1'000'000;
    const double rate = sampleRateHz / (inMegahertz ? 1'000'000.0 : 1000.0);
    return QLocale::c().toString(rate, 'g', 4) + (inMegahertz ? QStringLiteral(" MHz") : QStringLiteral(" kHz"));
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
    case platform::AudioCodec::Ape: return QStringLiteral("APE");
    case platform::AudioCodec::WavPack: return QStringLiteral("WavPack");
    case platform::AudioCodec::Tta: return QStringLiteral("TTA");
    case platform::AudioCodec::Tak: return QStringLiteral("TAK");
    case platform::AudioCodec::Shorten: return QStringLiteral("Shorten");
    case platform::AudioCodec::TrueHd: return QStringLiteral("TrueHD");
    case platform::AudioCodec::Dsd: return QStringLiteral("DSD");
    case platform::AudioCodec::Ac3: return QStringLiteral("AC-3");
    case platform::AudioCodec::Dts: return QStringLiteral("DTS");
    case platform::AudioCodec::Musepack: return QStringLiteral("Musepack");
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
        parts.append(rateText(format.sampleRateHz));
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
