#pragma once

#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"
#include "core/melometa/MelometaItems.h"
#include "core/model/Track.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

// Readers for the answers of MusicBrainz, ListenBrainz, Wikidata, Wikipedia
// and Wikimedia Commons. An entry that cannot be used is skipped; an answer
// fails with InvalidResponse only when it is not the JSON it should be, or
// lacks what it is about. Pure functions, no I/O.
namespace lmp::core::melometa {

// ListenBrainz's song search: its songs, in order.
[[nodiscard]] Result<QList<Track>> parseSongSearch(const QByteArray& payload);

// A MusicBrainz artist search: artist cards, best first. Weak matches are
// left out.
[[nodiscard]] Result<QList<catalog::CatalogItem>> parseArtistSearch(const QByteArray& payload);

// Release groups from a MusicBrainz search (weak matches left out) or an
// artist's own list. Compilations, live albums and the like are left out of
// the artist's list.
[[nodiscard]] Result<QList<ReleaseGroup>> parseAlbumSearch(const QByteArray& payload);
[[nodiscard]] Result<QList<ReleaseGroup>> parseArtistReleases(const QByteArray& payload);

struct ArtistFacts {
    QString id;
    QString name;
    // Most used first.
    QStringList genres;
    // The artist's Wikidata entity ("Q185828"); empty when none is linked.
    QString wikidataId;
};

[[nodiscard]] Result<ArtistFacts> parseArtistFacts(const QByteArray& payload);

// An album page from one release, or from the releases of a release group
// (the earliest one that lists its songs, an official one if there is any).
[[nodiscard]] Result<catalog::Detail> parseRelease(const QByteArray& payload);
[[nodiscard]] Result<catalog::Detail> parseReleasesOfGroup(const QByteArray& payload);

// ListenBrainz's similar artists, closest first, as cards.
[[nodiscard]] Result<QList<catalog::CatalogItem>> parseSimilarArtists(const QByteArray& payload, qsizetype limit);

// Where Wikidata says to read about an artist.
struct ArtistSources {
    // A picture on Wikimedia Commons, by its file name; may be empty.
    QString photoFile;
    // The first of the wanted languages that has an article; may be empty.
    QString articleLanguage;
    QString articleTitle;
};

// `languages`: the wanted Wikipedia languages ("de", "en"), best first.
[[nodiscard]] Result<ArtistSources> parseArtistSources(const QByteArray& payload, const QString& wikidataId,
                                                       const QStringList& languages);

struct Article {
    QString text;
    QString url;
};

[[nodiscard]] Result<Article> parseArticle(const QByteArray& payload);

struct Photo {
    QString url;
    QString author;
    QString license;
};

// Fails when the answer has no picture or does not name its licence: a
// picture is only shown with its credit.
[[nodiscard]] Result<Photo> parsePhoto(const QByteArray& payload);

} // namespace lmp::core::melometa
