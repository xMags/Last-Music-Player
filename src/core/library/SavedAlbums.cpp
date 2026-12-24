#include "core/library/SavedAlbums.h"

#include "core/db/CollectionRepository.h"
#include "core/library/CollectionActions.h"
#include "core/library/LinkImportService.h"
#include "core/melometa/MelometaItems.h"

namespace lmp::core {

SavedAlbums::SavedAlbums(LinkImportService& importer, db::CollectionRepository& collections, CollectionActions& actions)
    : m_importer(importer)
    , m_collections(collections)
    , m_actions(actions)
{
}

bool SavedAlbums::isSaved(const QString& sourceUrl) const
{
    return !sourceUrl.isEmpty()
        && m_collections.hasAlbumCollection(importedAlbumKey(melometa::MelometaTag, sourceUrl));
}

Result<void> SavedAlbums::save(const AlbumToSave& album)
{
    if (album.sourceUrl.isEmpty()) {
        return Failure::of(FailureKind::NotAvailable, QStringLiteral("the album has no address"));
    }
    const Result<ImportOutcome> stored = m_importer.store({.title = album.title,
                                                           .artist = album.artist,
                                                           .provider = melometa::MelometaTag,
                                                           .sourceUrl = album.sourceUrl,
                                                           .artworkUrl = album.artworkUrl,
                                                           .sourceLabel = QStringLiteral("Melometa"),
                                                           .kind = QStringLiteral("album"),
                                                           .tracks = album.tracks});
    if (!stored) {
        return stored.failure();
    }
    emit m_actions.albumsChanged();
    return Result<void>::success();
}

Result<void> SavedAlbums::remove(const QString& sourceUrl)
{
    return m_actions.deleteAlbum(importedAlbumKey(melometa::MelometaTag, sourceUrl));
}

} // namespace lmp::core
