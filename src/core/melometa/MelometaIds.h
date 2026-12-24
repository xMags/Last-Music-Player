#pragma once

#include <QString>
#include <QStringView>

// The ids and addresses of the free databases Melometa reads.
namespace lmp::core::melometa {

// A MusicBrainz id: a lower-case UUID, 8-4-4-4-12 hexadecimal digits.
[[nodiscard]] bool isMusicBrainzId(QStringView id);

// The front cover of a release or release group, 500 pixels wide; empty when
// the id is not valid. The address redirects to the picture.
[[nodiscard]] QString releaseCoverUrl(const QString& releaseId);
[[nodiscard]] QString releaseGroupCoverUrl(const QString& releaseGroupId);
// One picture of a release, by its Cover Art Archive number.
[[nodiscard]] QString releaseCoverUrl(const QString& releaseId, const QString& pictureId);

// The page of a recording, release group or artist on MusicBrainz: the
// lasting address songs, albums and artists are saved under.
[[nodiscard]] QString recordingUrl(const QString& id);
[[nodiscard]] QString releaseGroupUrl(const QString& id);
[[nodiscard]] QString releaseUrl(const QString& id);
[[nodiscard]] QString artistUrl(const QString& id);

} // namespace lmp::core::melometa
