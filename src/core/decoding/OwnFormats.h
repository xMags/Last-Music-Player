#pragma once

#include <QString>
#include <QStringList>

namespace lmp::core::decoding {

// The sound files the app decodes itself (SoundFile), because Windows has no
// decoder for them: by extension, lower case with the dot.
[[nodiscard]] const QStringList& ownExtensions();

// Films and clips, of which the app plays the sound.
[[nodiscard]] const QStringList& videoExtensions();

// One of either, which the app decodes without asking Windows first.
[[nodiscard]] bool isOwnFormat(const QString& filePath);

} // namespace lmp::core::decoding
