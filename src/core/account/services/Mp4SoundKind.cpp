#include "core/account/services/Mp4SoundKind.h"

#include <QByteArrayView>
#include <QtEndian>

#include <limits>

namespace lmp::core::account::services {

namespace {

// A part starts with its size in 4 bytes and its name in 4. A size of 1 means
// that the real one follows in 8 bytes, and 0 that the part ends with the file.
constexpr qint64 NameOffset = 4;
constexpr qint64 PartHeader = 8;
constexpr qint64 LongPartHeader = 16;

// Counted from the name "stsd": its version and number of entries, then the
// first entry's size and name.
constexpr qsizetype EntryNameOffset = 16;
// Counted from the name of the "alac" part inside that entry.
constexpr qsizetype DepthOffset = 13;
constexpr qsizetype RateOffset = 28;
constexpr int LargestDepth = 32;

template <typename Number>
[[nodiscard]] std::optional<Number> numberAt(const QByteArray& bytes, qint64 place)
{
    if (place < 0 || place > bytes.size() - static_cast<qint64>(sizeof(Number))) {
        return std::nullopt;
    }
    return qFromBigEndian<Number>(bytes.constData() + place);
}

[[nodiscard]] QByteArrayView nameAt(const QByteArray& bytes, qint64 place)
{
    return place <= bytes.size() - NameOffset ? QByteArrayView(bytes).sliced(place, NameOffset) : QByteArrayView();
}

// nullopt for a part that ends with the file, or is damaged.
[[nodiscard]] std::optional<qint64> partSize(const QByteArray& bytes, qint64 place)
{
    const std::optional<quint32> size = numberAt<quint32>(bytes, place);
    if (size == 1U) {
        const std::optional<qint64> longSize = numberAt<qint64>(bytes, place + PartHeader);
        return longSize && *longSize >= LongPartHeader ? longSize : std::nullopt;
    }
    return size && *size >= PartHeader ? std::optional<qint64>(*size) : std::nullopt;
}

[[nodiscard]] Mp4SoundKind alacKind(const QByteArray& description, qsizetype entryName)
{
    Mp4SoundKind kind{.codec = QStringLiteral("alac")};
    const qsizetype details = description.indexOf("alac", entryName + NameOffset);
    if (details < 0) {
        return kind;
    }
    const int depth = numberAt<quint8>(description, details + DepthOffset).value_or(0);
    kind.bitDepth = depth <= LargestDepth ? depth : 0;
    kind.sampleRate = qMax(0, numberAt<qint32>(description, details + RateOffset).value_or(0));
    return kind;
}

} // namespace

std::optional<qint64> mp4DescriptionPlace(const QByteArray& start)
{
    if (nameAt(start, NameOffset) != "ftyp") {
        return std::nullopt;
    }
    qint64 place = 0;
    while (place <= start.size() - PartHeader) {
        if (nameAt(start, place + NameOffset) == "moov") {
            return place;
        }
        const std::optional<qint64> size = partSize(start, place);
        if (!size || *size > std::numeric_limits<qint64>::max() - place) {
            return std::nullopt;
        }
        place += *size;
    }
    return place;
}

std::optional<Mp4SoundKind> mp4SoundKind(const QByteArray& description)
{
    if (nameAt(description, NameOffset) != "moov") {
        return std::nullopt;
    }
    // One for each track: a file can hold chapters or a picture beside the sound.
    for (qsizetype track = description.indexOf("stsd"); track >= 0; track = description.indexOf("stsd", track + 1)) {
        const qsizetype entryName = track + EntryNameOffset;
        const QByteArrayView name = nameAt(description, entryName);
        if (name == "alac") {
            return alacKind(description, entryName);
        }
        if (name == "mp4a") {
            return Mp4SoundKind{.codec = QStringLiteral("aac")};
        }
    }
    return std::nullopt;
}

} // namespace lmp::core::account::services
