#pragma once

#include "core/account/LibraryArtistContract.h"
#include "core/config/PrivateConfig.h"
#include "core/catalog/CatalogPaging.h"
#include "core/model/Track.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QStringView>

#include <optional>

// The catalogue as the account service sends it: regions, Home's discovery
// page, charts, shelves and detail pages. Plain values; nothing here is
// stored as it is. A song item carries the Track it plays as.
namespace lmp::core::catalog {

enum class ResourceType {
    Unknown,
    Song,
    Album,
    Playlist,
    Artist,
};

// "song" or "songs" and so on; Unknown otherwise.
[[nodiscard]] ResourceType parseResourceType(QStringView value);
// "song", "album", "playlist", "artist"; empty for Unknown.
[[nodiscard]] QString resourceTypeName(ResourceType type);
// "songs", "albums", "playlists", "artists"; empty for Unknown.
[[nodiscard]] QString resourceTypePlural(ResourceType type);

enum class ChartKind {
    Unknown,
    Global,
    City,
    Genre,
};

[[nodiscard]] ChartKind parseChartKind(QStringView value);
[[nodiscard]] QString chartKindName(ChartKind kind);

// Whose page an artist, album or playlist id names, where the id says so.
enum class PageSource {
    Other,
    // Somebody's own uploads. An uploader may be called what a famous artist
    // is called, so such a page opens by its id alone, never by a name.
    Upload,
    // Official releases that only some plans play.
    Plan,
};

// The source words the parsers compare against. They come from the private
// build configuration; in a build without it they are empty and the rules
// that need them are simply inactive. Tests make up their own.
struct SourceTags {
    // Tag of items that carry the catalogue's own numeric ids.
    QString catalog;
    // Tags whose songs and albums the service resolves directly; the first
    // is assumed when an item has none.
    QStringList stream;
    // Lower-case words naming where music comes from.
    QStringList labels;
    // Prefix of an external playlist id.
    QString externalPlaylistPrefix;
    // Tags of PageSource::Upload and PageSource::Plan.
    QStringList uploads;
    QStringList plan;

    [[nodiscard]] bool isCatalogTag(QStringView tag) const;
    [[nodiscard]] bool isStreamTag(QStringView tag) const;
    // `value`, trimmed and folded, is one of the labels.
    [[nodiscard]] bool isSourceLabel(QStringView value) const;
    // The prefix followed by 10 to 80 of [A-Za-z0-9_-]. False without a prefix.
    [[nodiscard]] bool isExternalPlaylistId(QStringView value) const;

    // By an id that is one of those tags, a dash and 1 to 200 of [A-Za-z0-9_.-].
    [[nodiscard]] PageSource pageSource(QStringView id) const;
    // The same, when `provider` is that tag too. Another server may use such ids for its own pages.
    [[nodiscard]] PageSource pageSource(QStringView provider, QStringView id) const;
    // The id of a playlist that the service opens by its id alone.
    [[nodiscard]] bool isPlaylistPageId(QStringView id) const;

    // The values of the private build configuration.
    [[nodiscard]] static SourceTags fromConfig(const PrivateConfig& config);
};

// A region code: two lower-case letters.
[[nodiscard]] bool isValidRegionCode(QStringView code);
// The trimmed, lower-cased code when it is valid.
[[nodiscard]] std::optional<QString> normalizeRegionCode(QStringView value);

struct Region {
    QString code;
    QString name;
    QString defaultLanguageTag;
};

struct ChartRef {
    QString region;
    ChartKind kind = ChartKind::Unknown;
    QString id;
    ResourceType resourceType = ResourceType::Unknown;

    friend bool operator==(const ChartRef&, const ChartRef&) = default;
};

// A region, a known kind, an id of 1 to 160 of [A-Za-z0-9_.-], a song, album
// or playlist type; city and genre charts list songs only, and a global
// chart's id is "top-<type>s".
[[nodiscard]] bool isValidChartRef(const ChartRef& chart);

struct ChartDescriptor {
    ChartRef ref;
    QString name;
    QString title;
    QString subtitle;
    QString regionName;

    friend bool operator==(const ChartDescriptor&, const ChartDescriptor&) = default;
};

struct CityChartGroup {
    QList<ChartDescriptor> charts;
    bool partial = false;
};

struct CityChartGroups {
    CityChartGroup indian;
    CityChartGroup international;
};

enum class ReleaseKind {
    None,
    Single,
    Ep,
};

// The identity an artist card opens its page by, and a catalogue artist id
// to try first when there is one.
struct ArtistPageTarget {
    account::LibraryArtistIdentity identity;
    QString catalogArtistId;
    friend bool operator==(const ArtistPageTarget&, const ArtistPageTarget&) = default;
};

// What a playlist card leads to instead of songs: a mood's or genre's
// playlists, or a decade's.
enum class PlaylistGroup {
    None,
    Mood,
    Decade,
};

struct CatalogItem {
    QString catalogId;
    ResourceType type = ResourceType::Unknown;
    QString title;
    // The artist, or a playlist's curator; never a source label.
    QString subtitle;
    QString artworkUrl;
    QString sourceUrl;
    QString releaseDate;
    QString description;
    QString contentRating;
    QStringList genreNames;
    QString recordLabel;
    // The song as it plays, for songs.
    std::optional<Track> track;
    // Set on artist cards that open by their provider identity.
    std::optional<ArtistPageTarget> artistTarget;
    // Set on album cards that open by their provider identity.
    std::optional<account::LibraryArtistIdentity> collectionTarget;
    // Set on playlist cards that open an external playlist.
    QString externalPlaylistId;
    // Set on playlist cards that hold a country's music: two lower-case letters.
    QString countryCode;
    PlaylistGroup leadsTo = PlaylistGroup::None;
    // Songs on an album, when the catalogue says; 0 otherwise.
    int trackCount = 0;
    ReleaseKind releaseKind = ReleaseKind::None;
    friend bool operator==(const CatalogItem&, const CatalogItem&) = default;
};

struct Shelf {
    QString id;
    QString title;
    // What a discovery shelf is about (home::categories), when the service
    // says so.
    QString category;
    // Whose list it is, lowercase; empty for the whole world's and where the
    // service doesn't say.
    QString country;
    ResourceType type = ResourceType::Unknown;
    QList<CatalogItem> items;
    // The full chart behind the shelf ("See all").
    std::optional<ChartRef> chart;
    // "See all" pages the shelf's whole list from
    // GET /v1/music/catalog/shelves/<id> (a discovery shelf's "seeAll": true).
    bool seeAll = false;
    // Where the next page starts, for lists the service pages.
    std::optional<int> nextOffset;
};

struct Chart {
    Shelf shelf;
    ChartDescriptor descriptor;
    bool stale = false;
};

// A country and the artists people there listen to most.
struct CountryArtists {
    // Two lower-case letters.
    QString code;
    QList<CatalogItem> artists;
};

struct CountryMusic {
    CountryArtists popular;
    QList<CatalogItem> topSongs;
};

struct Discovery {
    QString region;
    QString regionName;
    QList<Shelf> shelves;
    QList<ChartDescriptor> charts;
    std::optional<CityChartGroups> cityChartGroups;
    std::optional<Shelf> moodShelf;
    std::optional<Shelf> newReleasesShelf;
    std::optional<Shelf> newReleaseSongsShelf;
    std::optional<Shelf> hitsShelf;
    std::optional<Shelf> popularArtistsShelf;
    // A few other countries, from a service that has a page of each.
    QList<CountryArtists> countries;
    bool stale = false;
};

// An album, playlist or artist page: the item, its songs and, for artists,
// its sections.
struct Detail {
    CatalogItem item;
    QList<Track> tracks;
    QList<Shelf> sections;
    // Where the songs after these start, for a list that came in part.
    std::optional<int> nextOffset;
};

using ItemPage = CatalogPage<CatalogItem>;

// The sections an artist page can open in full.
enum class ArtistSection {
    TopSongs,
    Albums,
    Singles,
    SimilarArtists,
};

// "top-songs", "albums", "singles", "similar-artists".
[[nodiscard]] QString artistSectionId(ArtistSection section);
[[nodiscard]] std::optional<ArtistSection> parseArtistSectionId(QStringView id);

} // namespace lmp::core::catalog
