#pragma once

#include <QList>
#include <QString>

#include "core/library/SearchEntry.h"
#include "core/model/Track.h"
#include "ui/library/CollectionCardModel.h"

namespace lmp::ui {

struct SearchHits;

// What the library has for a search: the songs, and the artists, albums and playlists whose
// own name matches, as cards that open their pages.
struct LibraryResults {
    QList<core::Track> songs;
    QList<CollectionCardModel::Card> artists;
    QList<CollectionCardModel::Card> albums;
    QList<CollectionCardModel::Card> playlists;
};

[[nodiscard]] LibraryResults groupedLibraryResults(const SearchHits& hits, const QString& query);
[[nodiscard]] CollectionCardModel::Card libraryPlaylistCard(const core::Track& playlist);
// What the card opens.
[[nodiscard]] core::LibraryPage pageOf(const CollectionCardModel::Card& card);

} // namespace lmp::ui
