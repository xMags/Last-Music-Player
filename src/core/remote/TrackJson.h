#pragma once

#include "core/model/Track.h"

#include <QByteArray>
#include <QList>
#include <QString>

// The request bodies of the account service's song and playlist calls. The keys
// and shapes are those earlier versions used.
namespace lmp::core::remote::track_json {

// A remote song the account service can store: kind "remote", a source
// address that is safe to keep and, when `requireRemoteId`, a server id.
[[nodiscard]] bool isCompatibleAccountRemoteTrack(const Track& track, bool requireRemoteId = true);

// The account service's track object for `track` (see
// account::serializePortableTrack), or empty when the song is not compatible
// or the result would not be valid. The "provider" field is the source tag,
// else the origin unless that is "account".
[[nodiscard]] QByteArray accountTrackJson(const Track& track);

// {"name": <trimmed name>}, or empty when the trimmed name is empty.
[[nodiscard]] QByteArray accountPlaylistJson(const QString& name);

// {"sourceUrl": <trimmed address>}, or empty unless the trimmed text starts
// with "http://" or "https://".
[[nodiscard]] QByteArray accountPlaylistImportJson(const QString& sourceUrl);

// The playlist replacement body (account::serializePlaylistReplacement) for
// the trimmed name and every compatible song, in order.
[[nodiscard]] QByteArray accountPlaylistUpdateJson(const QString& name, const QList<Track>& tracks);

} // namespace lmp::core::remote::track_json
