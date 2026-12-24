#pragma once

#include "core/async/Result.h"
#include "core/model/Track.h"

#include <QList>
#include <QString>

namespace lmp::core {

class CollectionActions;
class LinkImportService;
namespace db {
class CollectionRepository;
} // namespace db

// An album page's album, as it is saved.
struct AlbumToSave {
    QString title;
    QString artist;
    QString artworkUrl;
    // The album's own web address; the album is known by it.
    QString sourceUrl;
    QList<Track> tracks;
};

// Albums found through Melometa that the listener saved: they go into the
// library on this PC with their songs, as an imported album does.
// CollectionActions::albumsChanged follows every change.
//
// GUI thread only (the database's owner). Every dependency outlives it.
class SavedAlbums {
public:
    SavedAlbums(LinkImportService& importer, db::CollectionRepository& collections, CollectionActions& actions);

    [[nodiscard]] bool isSaved(const QString& sourceUrl) const;
    [[nodiscard]] Result<void> save(const AlbumToSave& album);
    [[nodiscard]] Result<void> remove(const QString& sourceUrl);

private:
    LinkImportService& m_importer;
    db::CollectionRepository& m_collections;
    CollectionActions& m_actions;
};

} // namespace lmp::core
