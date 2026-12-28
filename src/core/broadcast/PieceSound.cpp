#include "core/broadcast/PieceSound.h"

#include <QByteArrayView>

#include <algorithm>
#include <optional>

namespace lmp::core::broadcast {

namespace {

constexpr qsizetype PacketBytes = 188;
constexpr unsigned PacketMark = 0x47;
constexpr QByteArrayView kTagMark{"ID3"};
constexpr qsizetype TagHeadBytes = 10;

[[nodiscard]] unsigned byteAt(QByteArrayView bytes, qsizetype position)
{
    return static_cast<unsigned char>(bytes.at(position));
}

// The number in the low `highBits` of a byte and all of the next.
[[nodiscard]] int numberAt(QByteArrayView bytes, qsizetype position, int highBits)
{
    const unsigned high = byteAt(bytes, position) & ((1U << highBits) - 1U);
    return static_cast<int>(high << 8 | byteAt(bytes, position + 1));
}

[[nodiscard]] QByteArrayView from(QByteArrayView bytes, qsizetype position)
{
    return bytes.sliced(std::min(position, bytes.size()));
}

// One packet of a transport stream.
struct Packet {
    int streamId = 0;
    // Something new begins in it: a table, or a stretch of sound.
    bool isFirst = false;
    QByteArrayView payload;
};

[[nodiscard]] Packet packetIn(QByteArrayView bytes)
{
    constexpr unsigned FirstFlag = 0x40;
    constexpr unsigned ExtraFlag = 0x20;
    constexpr unsigned PayloadFlag = 0x10;
    constexpr int StreamIdHighBits = 5;
    constexpr qsizetype HeadBytes = 4;

    Packet packet;
    packet.streamId = numberAt(bytes, 1, StreamIdHighBits);
    packet.isFirst = (byteAt(bytes, 1) & FirstFlag) != 0;
    const unsigned flags = byteAt(bytes, 3);
    if ((flags & PayloadFlag) != 0) {
        const bool hasExtra = (flags & ExtraFlag) != 0;
        packet.payload = from(bytes, HeadBytes + (hasExtra ? 1 + byteAt(bytes, HeadBytes) : 0));
    }
    return packet;
}

// A table without the checksum at its end.
[[nodiscard]] QByteArrayView tableIn(QByteArrayView payload)
{
    constexpr qsizetype HeadBytes = 3;
    constexpr qsizetype ChecksumBytes = 4;
    constexpr int LengthHighBits = 4;

    if (payload.isEmpty()) {
        return {};
    }
    const QByteArrayView table = from(payload, 1 + byteAt(payload, 0));
    if (table.size() < HeadBytes) {
        return {};
    }
    const qsizetype size = HeadBytes + numberAt(table, 1, LengthHighBits) - ChecksumBytes;
    return table.first(std::clamp(size, qsizetype{0}, table.size()));
}

// Which packets hold the list of what the stream consists of.
[[nodiscard]] std::optional<int> contentsIdIn(QByteArrayView payload)
{
    constexpr qsizetype FirstEntry = 8;
    constexpr qsizetype EntryBytes = 4;
    constexpr int IdHighBits = 5;

    const QByteArrayView table = tableIn(payload);
    for (qsizetype entry = FirstEntry; entry + EntryBytes <= table.size(); entry += EntryBytes) {
        const bool isProgram = byteAt(table, entry) != 0 || byteAt(table, entry + 1) != 0;
        if (isProgram) {
            return numberAt(table, entry + 2, IdHighBits);
        }
    }
    return std::nullopt;
}

[[nodiscard]] bool isSoundType(unsigned type)
{
    constexpr unsigned Mpeg1Audio = 0x03;
    constexpr unsigned Mpeg2Audio = 0x04;
    constexpr unsigned AacAudio = 0x0F;
    return type == Mpeg1Audio || type == Mpeg2Audio || type == AacAudio;
}

[[nodiscard]] std::optional<int> soundIdIn(QByteArrayView payload)
{
    constexpr qsizetype HeadBytes = 12;
    constexpr qsizetype EntryBytes = 5;
    constexpr int IdHighBits = 5;
    constexpr int LengthHighBits = 4;

    const QByteArrayView table = tableIn(payload);
    if (table.size() < HeadBytes) {
        return std::nullopt;
    }
    qsizetype entry = HeadBytes + numberAt(table, 10, LengthHighBits);
    while (entry + EntryBytes <= table.size()) {
        if (isSoundType(byteAt(table, entry))) {
            return numberAt(table, entry + 1, IdHighBits);
        }
        entry += EntryBytes + numberAt(table, entry + 3, LengthHighBits);
    }
    return std::nullopt;
}

// Drops what stands in front of a stretch of sound: when to play it.
[[nodiscard]] QByteArrayView withoutHead(QByteArrayView payload)
{
    constexpr QByteArrayView Mark{"\0\0\1", 3};
    constexpr qsizetype FixedBytes = 9;
    if (payload.size() < FixedBytes || !payload.startsWith(Mark)) {
        return {};
    }
    return from(payload, FixedBytes + byteAt(payload, 8));
}

[[nodiscard]] QByteArray soundInPackets(QByteArrayView stream)
{
    QByteArray sound;
    std::optional<int> contentsId;
    std::optional<int> soundId;
    while (stream.size() >= PacketBytes && byteAt(stream, 0) == PacketMark) {
        const Packet packet = packetIn(stream.first(PacketBytes));
        stream = stream.sliced(PacketBytes);
        if (packet.streamId == 0 && packet.isFirst && !contentsId) {
            contentsId = contentsIdIn(packet.payload);
        } else if (packet.streamId == contentsId && packet.isFirst && !soundId) {
            soundId = soundIdIn(packet.payload);
        } else if (packet.streamId == soundId) {
            sound += packet.isFirst ? withoutHead(packet.payload) : packet.payload;
        }
    }
    return sound;
}

// The tags hold the time and sometimes a title.
[[nodiscard]] QByteArrayView withoutTags(QByteArrayView content)
{
    constexpr qsizetype SizePosition = 6;
    constexpr int SizeBitsPerByte = 7;
    while (content.size() > TagHeadBytes && content.startsWith(kTagMark)) {
        qsizetype size = 0;
        for (qsizetype position = SizePosition; position < TagHeadBytes; ++position) {
            size = size << SizeBitsPerByte | (byteAt(content, position) & 0x7F);
        }
        content = from(content, TagHeadBytes + size);
    }
    return content;
}

[[nodiscard]] bool startsWithFrame(QByteArrayView content)
{
    return content.size() >= 2 && byteAt(content, 0) == 0xFF && (byteAt(content, 1) & 0xE0) == 0xE0;
}

} // namespace

QByteArray soundInPiece(const QByteArray& piece)
{
    const bool isPackets =
        piece.size() > PacketBytes && byteAt(piece, 0) == PacketMark && byteAt(piece, PacketBytes) == PacketMark;
    if (isPackets) {
        return soundInPackets(piece);
    }
    const QByteArrayView content = withoutTags(piece);
    return startsWithFrame(content) ? content.toByteArray() : QByteArray();
}

} // namespace lmp::core::broadcast
