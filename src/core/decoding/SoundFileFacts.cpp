#include "core/decoding/SoundFileFacts.h"

#include <QByteArrayView>
#include <QLatin1StringView>

#include <algorithm>
#include <cstdint>
#include <initializer_list>

#include "core/library/EmbeddedArtwork.h"

namespace lmp::core::decoding {

namespace {

using platform::AudioCodec;

constexpr int BitsPerDsdByte = 8;

[[nodiscard]] QString textOf(const AVDictionary* tags, const char* key)
{
    const AVDictionaryEntry* entry = av_dict_get(tags, key, nullptr, 0);
    if (entry == nullptr) {
        return {};
    }
    // Old formats don't say how their text is written; then it is as this PC writes.
    const QByteArrayView bytes(entry->value);
    const QString text = bytes.isValidUtf8() ? QString::fromUtf8(bytes) : QString::fromLocal8Bit(bytes);
    return text.trimmed();
}

// Linear samples only: A-law, mu-law and ADPCM lose some of the sound.
[[nodiscard]] bool isPlainPcm(AVCodecID codec)
{
    const AVCodecDescriptor* descriptor = avcodec_descriptor_get(codec);
    return descriptor != nullptr && QLatin1StringView(descriptor->name).startsWith(QLatin1StringView("pcm_"))
        && (descriptor->props & AV_CODEC_PROP_LOSSLESS) != 0;
}

[[nodiscard]] AudioCodec codecOf(AVCodecID codec)
{
    if (isDsd(codec)) {
        return AudioCodec::Dsd;
    }
    switch (codec) {
    case AV_CODEC_ID_AAC:
    case AV_CODEC_ID_AAC_LATM: return AudioCodec::Aac;
    case AV_CODEC_ID_MP3: return AudioCodec::Mp3;
    case AV_CODEC_ID_FLAC: return AudioCodec::Flac;
    case AV_CODEC_ID_ALAC: return AudioCodec::Alac;
    case AV_CODEC_ID_OPUS: return AudioCodec::Opus;
    case AV_CODEC_ID_VORBIS: return AudioCodec::Vorbis;
    case AV_CODEC_ID_APE: return AudioCodec::Ape;
    case AV_CODEC_ID_WAVPACK: return AudioCodec::WavPack;
    case AV_CODEC_ID_TTA: return AudioCodec::Tta;
    case AV_CODEC_ID_TAK: return AudioCodec::Tak;
    case AV_CODEC_ID_SHORTEN: return AudioCodec::Shorten;
    case AV_CODEC_ID_MLP:
    case AV_CODEC_ID_TRUEHD: return AudioCodec::TrueHd;
    case AV_CODEC_ID_AC3:
    case AV_CODEC_ID_EAC3: return AudioCodec::Ac3;
    case AV_CODEC_ID_DTS: return AudioCodec::Dts;
    case AV_CODEC_ID_MUSEPACK7:
    case AV_CODEC_ID_MUSEPACK8: return AudioCodec::Musepack;
    default: return isPlainPcm(codec) ? AudioCodec::Pcm : AudioCodec::Other;
    }
}

// WavPack can leave some of the sound out, and says so in its first block.
[[nodiscard]] bool isLossyWavPack(const SoundFileInput& input)
{
    constexpr int FlagsOffset = 24;
    constexpr char HybridFlag = 0x08;
    const QByteArray& head = input.head();
    return input.sound().codecpar->codec_id == AV_CODEC_ID_WAVPACK && head.startsWith("wvpk")
        && head.size() > FlagsOffset && (head[FlagsOffset] & HybridFlag) != 0;
}

[[nodiscard]] bool isPicture(const AVStream& stream)
{
    return (stream.disposition & AV_DISPOSITION_ATTACHED_PIC) != 0 && stream.attached_pic.size > 0
        && static_cast<std::size_t>(stream.attached_pic.size) <= MaxEmbeddedArtworkBytes;
}

[[nodiscard]] bool isFrontCover(const AVStream& stream)
{
    return textOf(stream.metadata, "comment").contains(QLatin1StringView("front"), Qt::CaseInsensitive);
}

} // namespace

bool isDsd(AVCodecID codec)
{
    return codec == AV_CODEC_ID_DSD_LSBF || codec == AV_CODEC_ID_DSD_MSBF || codec == AV_CODEC_ID_DSD_LSBF_PLANAR
        || codec == AV_CODEC_ID_DSD_MSBF_PLANAR || codec == AV_CODEC_ID_DST;
}

bool isEndless(const SoundFileInput& input)
{
    return QLatin1StringView(input.format().iformat->name) == QLatin1StringView("libgme");
}

SongTags tagsOf(const SoundFileInput& input)
{
    const auto text = [&input](std::initializer_list<const char*> keys) {
        for (const char* key : keys) {
            // Some containers keep them with the sound rather than the file.
            for (const AVDictionary* place : {input.format().metadata, input.sound().metadata}) {
                if (const QString found = textOf(place, key); !found.isEmpty()) {
                    return found;
                }
            }
        }
        return QString();
    };
    // Console music names its game and author.
    return {.title = text({"title", "song"}),
            .artist = text({"artist", "author"}),
            .album = text({"album", "game"}),
            .genre = text({"genre"})};
}

QByteArray coverOf(const SoundFileInput& input)
{
    const AVStream* cover = nullptr;
    for (unsigned int i = 0; i < input.format().nb_streams; ++i) {
        const AVStream* stream = input.format().streams[i];
        if (isPicture(*stream) && (cover == nullptr || (isFrontCover(*stream) && !isFrontCover(*cover)))) {
            cover = stream;
        }
    }
    if (cover == nullptr) {
        return {};
    }
    return QByteArray(reinterpret_cast<const char*>(cover->attached_pic.data), cover->attached_pic.size);
}

platform::AudioFormat storedFormatOf(const SoundFileInput& input)
{
    const AVCodecParameters& sound = *input.sound().codecpar;
    platform::AudioFormat format;
    format.codec = isLossyWavPack(input) ? AudioCodec::Other : codecOf(sound.codec_id);
    format.channels = sound.ch_layout.nb_channels;
    const std::int64_t bitrate = sound.bit_rate > 0 ? sound.bit_rate : input.format().bit_rate;
    format.bitrate = static_cast<int>(std::clamp<std::int64_t>(bitrate, 0, INT32_MAX));
    if (format.codec == AudioCodec::Dsd) {
        // FFmpeg counts its bytes, not its bits.
        format.sampleRateHz = sound.sample_rate * BitsPerDsdByte;
        format.bitsPerSample = 1;
        return format;
    }
    format.sampleRateHz = sound.sample_rate;
    format.bitsPerSample = sound.bits_per_raw_sample > 0 ? sound.bits_per_raw_sample : sound.bits_per_coded_sample;
    return format;
}

} // namespace lmp::core::decoding
