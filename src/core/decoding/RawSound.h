#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <optional>

namespace lmp::core::decoding {

// How to read a file that holds bare samples and nothing that describes them.
struct RawSound {
    QByteArray format; // FFmpeg's name for it
    int sampleRateHz = 0;
    int channels = 0;
};

// The extensions of such files, lower case with the dot.
[[nodiscard]] const QStringList& rawExtensions();

// Told from the extension alone: the kind of samples is certain, and the rate
// and channels are the usual ones. Nothing for any other file.
[[nodiscard]] std::optional<RawSound> rawSoundOf(const QString& filePath);

} // namespace lmp::core::decoding
