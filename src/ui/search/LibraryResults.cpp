#include "ui/search/LibraryResults.h"

#include <QCoreApplication>
#include <QUrl>

#include "core/library/BrowseGroupingPolicy.h"
#include "core/model/CatalogSourceKey.h"
#include "core/text/StoredTexts.h"
#include "ui/player/CoverSource.h"
#include "ui/search/SearchSource.h"

namespace lmp::ui {

namespace {

using core::BrowseResultEntity;
using core::BrowseResultInput;
using core::BrowseResultKind;
using core::text::shownText;

[[nodiscard]] QString songCount(qsizetype count)
{
    return QCoreApplication::translate("lmp::ui::SearchViewModel", "%n song(s)", nullptr, static_cast<int>(count));
}

// The songs, then the playlists.
[[nodiscard]] QList<BrowseResultInput> inputsOf(const SearchHits& hits)
{
    QList<BrowseResultInput> inputs;
    for (const core::Track& song : hits.songs) {
        inputs.append({.kind = BrowseResultKind::Song,
                       .title = song.title,
                       .artist = song.artist,
                       .album = song.album,
                       .year = {},
                       .duration = song.durationText,
                       .key = core::catalogSourceKey(song),
                       .count = 0});
    }
    for (const core::Track& playlist : hits.playlists) {
        inputs.append({.kind = BrowseResultKind::Playlist,
                       .title = playlist.title,
                       .artist = {},
                       .album = {},
                       .year = {},
                       .duration = {},
                       .key = playlist.sourceUrl,
                       .count = playlist.trackCount});
    }
    return inputs;
}

// The first cover among the songs behind an artist or album.
[[nodiscard]] QUrl coverOf(const BrowseResultEntity& entity, const QList<core::Track>& songs)
{
    for (const qsizetype index : entity.memberIndices) {
        if (index >= songs.size()) {
            continue;
        }
        const QUrl url = CoverSource::forLibraryTrack(songs.at(index)).displayUrl();
        if (!url.isEmpty()) {
            return url;
        }
    }
    return {};
}

void addEntity(LibraryResults& results, const BrowseResultEntity& entity, const SearchHits& hits)
{
    switch (entity.kind) {
    case BrowseResultKind::Song:
        if (entity.representativeIndex < hits.songs.size()) {
            results.songs.append(hits.songs.at(entity.representativeIndex));
        }
        return;
    case BrowseResultKind::Album:
        results.albums.append({.kind = QStringLiteral("album"),
                               .key = entity.title,
                               .title = shownText(entity.title),
                               .subtitle = shownText(entity.subtitle),
                               .artworkUrl = coverOf(entity, hits.songs)});
        return;
    case BrowseResultKind::Artist:
        results.artists.append({.kind = QStringLiteral("artist"),
                                .key = entity.title,
                                .title = shownText(entity.title),
                                .subtitle = songCount(entity.memberIndices.size()),
                                .artworkUrl = coverOf(entity, hits.songs)});
        return;
    case BrowseResultKind::Playlist: {
        const qsizetype index = entity.representativeIndex - hits.songs.size();
        if (index >= 0 && index < hits.playlists.size()) {
            results.playlists.append(libraryPlaylistCard(hits.playlists.at(index)));
        }
        return;
    }
    }
}

} // namespace

CollectionCardModel::Card libraryPlaylistCard(const core::Track& playlist)
{
    return {.kind = QStringLiteral("playlist"),
            .key = playlist.sourceUrl,
            .title = playlist.title,
            .subtitle = songCount(playlist.trackCount)};
}

core::LibraryPage pageOf(const CollectionCardModel::Card& card)
{
    return {.kind = card.kind,
            .key = card.key,
            .title = card.title,
            .subtitle = card.subtitle,
            .artworkUrl = card.artworkUrl.toString(),
            .artworkId = card.artworkId};
}

LibraryResults groupedLibraryResults(const SearchHits& hits, const QString& query)
{
    LibraryResults results;
    const core::GroupedBrowseResults grouped = core::buildGroupedBrowseResults(inputsOf(hits), query, false);
    for (const core::BrowseResultGroup& group : grouped.groups) {
        for (const BrowseResultEntity& entity : group.items) {
            addEntity(results, entity, hits);
        }
    }
    return results;
}

} // namespace lmp::ui
