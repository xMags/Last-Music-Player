#pragma once

#include <QString>
#include <QStringList>

namespace lmp::core::decoding {

// The music files the app decodes itself (SoundFile), because Windows has no
// decoder for them: by extension, lower case with the dot.
[[nodiscard]] const QStringList& ownExtensions();

[[nodiscard]] bool isOwnFormat(const QString& filePath);

} // namespace lmp::core::decoding
