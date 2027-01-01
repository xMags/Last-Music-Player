#pragma once

#include <QByteArray>
#include <QString>

#include <optional>

namespace lmp::core::account::services {

// What an MP4 file holds: AAC ("aac") or ALAC ("alac"), which share
// the .m4a name. The depth and rate are known for ALAC only.
struct Mp4SoundKind {
    QString codec;
    int bitDepth = 0;
    int sampleRate = 0;
};

// Where the file's "moov" part starts, which says what the file holds. It stands
// at the front, or behind the sound. nullopt when `start`, the first bytes of the
// file, are no MP4's. The place can lie behind the end of `start`.
[[nodiscard]] std::optional<qint64> mp4DescriptionPlace(const QByteArray& start);

// Reads the kind from the first bytes of that part.
[[nodiscard]] std::optional<Mp4SoundKind> mp4SoundKind(const QByteArray& description);

} // namespace lmp::core::account::services
