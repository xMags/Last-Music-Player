#include "core/playback/SoundFrameSplitter.h"

#include <array>
#include <cstddef>
#include <optional>
#include <utility>

namespace lmp::core {

using platform::AudioCodec;

namespace {

// Enough to read either kind of header.
constexpr qsizetype HeaderBytes = 7;

struct Header {
    SoundFrame frame;
    qsizetype size = 0;
};

[[nodiscard]] unsigned byteAt(const QByteArray& bytes, qsizetype position)
{
    return static_cast<unsigned char>(bytes.at(position));
}

[[nodiscard]] std::optional<Header> aacHeaderAt(const QByteArray& bytes, qsizetype position)
{
    constexpr std::array Rates{96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350};
    constexpr int SamplesPerBlock = 1024;
    constexpr int Stereo = 2;

    const unsigned third = byteAt(bytes, position + 2);
    const unsigned fourth = byteAt(bytes, position + 3);
    const std::size_t rate = (third >> 2) & 0x0F;
    const qsizetype size = ((fourth & 0x03) << 11) | (byteAt(bytes, position + 4) << 3) | (byteAt(bytes, position + 5) >> 5);
    if (rate >= Rates.size() || size <= HeaderBytes) {
        return std::nullopt;
    }

    const int channels = static_cast<int>(((third & 0x01) << 2) | (fourth >> 6));
    const int blocks = static_cast<int>(byteAt(bytes, position + 6) & 0x03) + 1;
    Header header;
    header.size = size;
    header.frame.codec = AudioCodec::Aac;
    header.frame.sampleRateHz = Rates.at(rate);
    // None means that the sound itself says so.
    header.frame.channels = channels > 0 ? channels : Stereo;
    header.frame.samples = blocks * SamplesPerBlock;
    return header;
}

[[nodiscard]] std::optional<Header> mp3HeaderAt(const QByteArray& bytes, qsizetype position)
{
    constexpr std::array FullKbps{0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320};
    constexpr std::array HalfKbps{0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160};
    constexpr std::array Rates{44100, 48000, 32000};
    constexpr unsigned Mpeg1 = 3;
    constexpr unsigned Mpeg2 = 2;
    constexpr unsigned Mono = 3;
    constexpr int BitsPerByte = 8;

    const unsigned version = (byteAt(bytes, position + 1) >> 3) & 0x03;
    const unsigned third = byteAt(bytes, position + 2);
    const std::size_t kbpsIndex = third >> 4;
    const std::size_t rateIndex = (third >> 2) & 0x03;
    const bool isKnownVersion = version != 1;
    if (!isKnownVersion || kbpsIndex == 0 || kbpsIndex >= FullKbps.size() || rateIndex >= Rates.size()) {
        return std::nullopt;
    }

    const bool isFull = version == Mpeg1;
    const int kbps = isFull ? FullKbps.at(kbpsIndex) : HalfKbps.at(kbpsIndex);
    const int divisor = isFull ? 1 : (version == Mpeg2 ? 2 : 4);
    const int padding = static_cast<int>((third >> 1) & 0x01);
    Header header;
    header.frame.codec = AudioCodec::Mp3;
    header.frame.sampleRateHz = Rates.at(rateIndex) / divisor;
    header.frame.channels = (byteAt(bytes, position + 3) >> 6) == Mono ? 1 : 2;
    header.frame.samples = isFull ? 1152 : 576;
    header.size = header.frame.samples / BitsPerByte * kbps * 1000 / header.frame.sampleRateHz + padding;
    return header;
}

[[nodiscard]] std::optional<Header> headerAt(const QByteArray& bytes, qsizetype position)
{
    const unsigned second = byteAt(bytes, position + 1);
    if (byteAt(bytes, position) != 0xFF) {
        return std::nullopt;
    }
    if ((second & 0xF6) == 0xF0) {
        return aacHeaderAt(bytes, position);
    }
    const bool isLayerThree = (second & 0xE6) == 0xE2;
    return isLayerThree ? mp3HeaderAt(bytes, position) : std::nullopt;
}

} // namespace

QList<SoundFrame> SoundFrameSplitter::split(const QByteArray& arrived)
{
    m_rest += arrived;
    QList<SoundFrame> frames;
    qsizetype position = 0;
    while (position + HeaderBytes <= m_rest.size()) {
        std::optional<Header> header = headerAt(m_rest, position);
        if (!header) {
            m_last = {};
            ++position;
            continue;
        }
        const qsizetype end = position + header->size;
        const bool needsProof = !header->frame.soundsLike(m_last);
        if (m_rest.size() < end + (needsProof ? HeaderBytes : 0)) {
            break; // the rest is still to come
        }
        if (needsProof && !isProven(header->frame, end)) {
            m_last = {};
            ++position;
            continue;
        }
        m_last = header->frame;
        header->frame.bytes = m_rest.sliced(position, header->size);
        frames.append(std::move(header->frame));
        position = end;
    }
    m_rest.remove(0, position);
    return frames;
}

// Sound can look like a header by chance, but not twice in the right place.
bool SoundFrameSplitter::isProven(const SoundFrame& frame, qsizetype nextPosition) const
{
    const std::optional<Header> next = headerAt(m_rest, nextPosition);
    return next && next->frame.soundsLike(frame);
}

} // namespace lmp::core
