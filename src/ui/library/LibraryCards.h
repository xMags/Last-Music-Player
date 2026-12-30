#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QtGlobal>

#include "ui/library/CollectionCardModel.h"

namespace lmp::core {
class HomeMixService;
class TrackActions;
} // namespace lmp::core

namespace lmp::core::db {
class GroupQueries;
class LibraryQueries;
} // namespace lmp::core::db

namespace lmp::ui {

// An album or an artist of the library as a card, with what the Library sorts
// it by.
struct LibraryCard {
    CollectionCardModel::Card card;
    // Seconds since 1970; 0 or less when it is not known.
    double addedAt = 0;
    int songCount = 0;
};

// How long ago something was added, as Recently added groups it.
enum class AddedWhen {
    Today,
    ThisWeek,
    ThisMonth,
    Earlier,
};

[[nodiscard]] AddedWhen addedWhen(double addedAt, const QDateTime& now);

[[nodiscard]] QList<LibraryCard> libraryAlbums(core::db::GroupQueries& groups);
[[nodiscard]] QList<LibraryCard> libraryArtists(core::db::GroupQueries& groups);
// Liked Songs and the other system playlists with songs, then the user's own.
[[nodiscard]] QList<CollectionCardModel::Card> libraryPlaylists(core::db::LibraryQueries& library,
                                                                core::TrackActions& actions);
// Today's generated mixes, on their silk.
[[nodiscard]] QList<CollectionCardModel::Card> libraryMixes(const core::HomeMixService& mixes);

} // namespace lmp::ui
