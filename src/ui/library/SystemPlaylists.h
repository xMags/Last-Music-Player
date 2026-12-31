#pragma once

#include <QList>
#include <QString>

#include <optional>

#include "core/db/LibraryQueryTypes.h"

namespace lmp::ui {

// The library's three system playlists, as the current app defines them
// (MainWindow.LibraryHydration.cpp 186-188 and the queries after 300):
// Favourites (liked songs, newest like first), Most Played (played songs,
// most played first) and New Songs (the songs added last, newest first).
struct SystemPlaylist {
    QString key;
    QString title;
    QString description;
    // The name of its picture (PlaceholderArtImageProvider::playlistSource).
    QString cover;
    // The songs' query; the caller sets paging.
    core::db::TrackQuery query;
};

[[nodiscard]] const QList<SystemPlaylist>& systemPlaylists();
[[nodiscard]] std::optional<SystemPlaylist> systemPlaylist(const QString& key);

} // namespace lmp::ui
