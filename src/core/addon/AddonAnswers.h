#pragma once

#include "core/addon/AddonItems.h"
#include "core/catalog/CatalogModels.h"
#include "core/catalog/CatalogParser.h"
#include "core/model/Track.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QtGlobal>

#include <optional>

// Readers for an addon's answers about music (docs/PLAYBACK_ADDONS.md).
// Each gives nothing when the answer is not of its kind.
namespace lmp::core::addon {

struct AddonFindings {
    catalog::SearchAll found;
    // Videos of songs, shown apart from the songs.
    QList<Track> videos;
    QList<catalog::CatalogItem> podcasts;

    [[nodiscard]] bool isEmpty() const;
};

[[nodiscard]] std::optional<AddonFindings> parseSearch(const QByteArray& body, const AddonHost& host);
[[nodiscard]] std::optional<QStringList> parseSuggestions(const QByteArray& body);

// The artist, their songs, and sections named as ArtistSection does, with
// "videos" and "playlists" after them.
[[nodiscard]] std::optional<catalog::Detail> parseArtistPage(const QByteArray& body, const AddonHost& host);
[[nodiscard]] std::optional<catalog::Detail> parseAlbumPage(const QByteArray& body, const AddonHost& host);
[[nodiscard]] std::optional<catalog::Detail> parsePlaylistPage(const QByteArray& body, const AddonHost& host);
// The show, with its episodes as tracks.
[[nodiscard]] std::optional<catalog::Detail> parsePodcastPage(const QByteArray& body, const AddonHost& host);

// {"songs": []}, {"stations": []} and {"podcasts": []}.
[[nodiscard]] std::optional<QList<Track>> parseSongList(const QByteArray& body, const AddonHost& host);
[[nodiscard]] std::optional<QList<Track>> parseStations(const QByteArray& body, const AddonHost& host);
[[nodiscard]] std::optional<QList<catalog::CatalogItem>> parsePodcasts(const QByteArray& body, const AddonHost& host);

// A tile that leads to playlists.
struct AddonMood {
    // The same in every language.
    QString id;
    QString title;
    // "#rrggbb", or empty.
    QString color;

    friend bool operator==(const AddonMood&, const AddonMood&) = default;
};

struct AddonMoods {
    QList<AddonMood> moods;
    QList<AddonMood> genres;
    QList<AddonMood> decades;

    [[nodiscard]] bool isEmpty() const { return moods.isEmpty() && genres.isEmpty() && decades.isEmpty(); }
};

[[nodiscard]] std::optional<AddonMoods> parseMoods(const QByteArray& body);

// What is behind a tile: rows of playlists.
struct AddonMoodPage {
    QString title;
    QList<catalog::Shelf> rows;
};

[[nodiscard]] std::optional<AddonMoodPage> parseMoodPage(const QByteArray& body, const AddonHost& host);

struct AddonLyrics {
    QString text;
    // Who they are from, shown below them.
    QString source;
};

[[nodiscard]] std::optional<AddonLyrics> parseLyricsText(const QByteArray& body);

// Part of a song that is no music.
struct AddonSkip {
    qint64 startMs = 0;
    qint64 endMs = 0;

    friend bool operator==(const AddonSkip&, const AddonSkip&) = default;
};

// In order, without overlaps.
[[nodiscard]] std::optional<QList<AddonSkip>> parseSkips(const QByteArray& body);

} // namespace lmp::core::addon
