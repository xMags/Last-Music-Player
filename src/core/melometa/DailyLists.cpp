#include "core/melometa/DailyLists.h"

#include "core/catalog/CatalogValues.h"
#include "core/melometa/HomeCountry.h"
#include "core/melometa/MelometaIds.h"
#include "core/melometa/MelometaItems.h"
#include "core/melometa/SongList.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSet>
#include <QtConcurrent/QtConcurrentRun>

#include <utility>

namespace lmp::core::melometa {

namespace {

namespace values = catalog::catalog_values;

constexpr int kFormat = 1;
// More than Home or a "See all" page has use for.
constexpr qsizetype kLongestList = 200;
constexpr qsizetype kMostGroups = 24;
constexpr qsizetype kLeadingArtists = 3;

[[nodiscard]] QString idIn(const QJsonObject& object, const char* key)
{
    const QString id = values::text(object, key).toLower();
    return isMusicBrainzId(id) ? id : QString();
}

[[nodiscard]] QString coverIn(const QJsonObject& object)
{
    static const QRegularExpression number(QStringLiteral("\\A[0-9]{1,20}\\z"));
    const QString release = idIn(object, "coverRelease");
    const QString picture = values::text(object, "cover");
    return !release.isEmpty() && number.match(picture).hasMatch() ? releaseCoverUrl(release, picture) : QString();
}

[[nodiscard]] catalog::ReleaseKind releaseKindIn(const QJsonObject& object)
{
    const QString kind = values::text(object, "kind");
    if (kind == QLatin1StringView("single")) {
        return catalog::ReleaseKind::Single;
    }
    return kind == QLatin1StringView("ep") ? catalog::ReleaseKind::Ep : catalog::ReleaseKind::None;
}

[[nodiscard]] std::optional<catalog::CatalogItem> releaseIn(const QJsonObject& object)
{
    const ReleaseGroup group{.id = idIn(object, "id"),
                             .title = values::text(object, "title"),
                             .artistName = values::text(object, "artist"),
                             .firstReleaseDate = values::text(object, "date"),
                             .kind = releaseKindIn(object)};
    if (group.id.isEmpty() || group.title.isEmpty()) {
        return std::nullopt;
    }
    catalog::CatalogItem item = releaseGroupItem(group);
    if (const QString cover = coverIn(object); !cover.isEmpty()) {
        item.artworkUrl = cover;
    }
    return item;
}

[[nodiscard]] std::optional<catalog::CatalogItem> artistIn(const QJsonObject& object)
{
    const QString id = idIn(object, "id");
    const QString name = values::text(object, "name");
    return id.isEmpty() || name.isEmpty() ? std::nullopt : std::optional(artistItem(id, name));
}

[[nodiscard]] std::optional<catalog::CatalogItem> songIn(const QJsonObject& object)
{
    const ListedSong song{.recordingId = idIn(object, "id"),
                          .title = values::text(object, "title"),
                          .artistId = idIn(object, "artistId"),
                          .artistName = values::text(object, "artist"),
                          .albumReleaseId = idIn(object, "releaseId"),
                          .albumTitle = values::text(object, "album"),
                          .coverUrl = coverIn(object)};
    if (song.recordingId.isEmpty() || song.title.isEmpty()) {
        return std::nullopt;
    }
    return songItem(trackOf(song));
}

using ReadItem = std::optional<catalog::CatalogItem> (*)(const QJsonObject&);

[[nodiscard]] catalog::Shelf emptyShelf(const QString& id, const QString& title, catalog::ResourceType type)
{
    catalog::Shelf shelf;
    shelf.id = id;
    shelf.title = title;
    shelf.type = type;
    return shelf;
}

[[nodiscard]] QList<catalog::CatalogItem> itemsOf(const QJsonValue& entries, ReadItem readItem)
{
    QList<catalog::CatalogItem> items;
    for (const QJsonValue& entry : entries.toArray()) {
        if (items.size() >= kLongestList) {
            break;
        }
        if (std::optional<catalog::CatalogItem> item = readItem(entry.toObject())) {
            items.append(std::move(*item));
        }
    }
    return items;
}

// Song lists with names of their own: the genres and the decades.
[[nodiscard]] QList<catalog::Shelf> songGroupsOf(const QString& idPrefix, const QJsonValue& entries)
{
    QList<catalog::Shelf> groups;
    for (const QJsonValue& entry : entries.toArray()) {
        const QJsonObject object = entry.toObject();
        const QString id = values::text(object, "id");
        const QString name = values::text(object, "name");
        if (id.isEmpty() || name.isEmpty() || groups.size() >= kMostGroups) {
            continue;
        }
        catalog::Shelf group = emptyShelf(idPrefix + id, name, catalog::ResourceType::Song);
        group.items = itemsOf(object.value(QLatin1StringView("songs")), songIn);
        if (!group.items.isEmpty()) {
            groups.append(std::move(group));
        }
    }
    return groups;
}

[[nodiscard]] QList<DailyLists::Country> countriesOf(const QJsonValue& entries)
{
    QList<DailyLists::Country> countries;
    QSet<QString> known;
    for (const QJsonValue& entry : entries.toArray()) {
        const QJsonObject object = entry.toObject();
        const QString code = values::text(object, "code");
        // Only real codes: they become file names.
        if (!isCountryCode(code) || known.contains(code)) {
            continue;
        }
        known.insert(code);
        const QList<catalog::CatalogItem> artists = itemsOf(object.value(QLatin1StringView("artists")), artistIn);
        countries.append({.code = code, .artists = artists.mid(0, kLeadingArtists)});
    }
    return countries;
}

} // namespace

DailyLists DailyLists::named()
{
    using catalog::ResourceType;

    DailyLists lists;
    lists.newSongs = emptyShelf(NewSongs, QCoreApplication::translate("Melometa", "New Songs"), ResourceType::Song);
    lists.newReleases =
        emptyShelf(NewReleases, QCoreApplication::translate("Melometa", "New Albums"), ResourceType::Album);
    lists.biggestHits =
        emptyShelf(BiggestHits, QCoreApplication::translate("Melometa", "Biggest hits"), ResourceType::Playlist);
    lists.popularArtists =
        emptyShelf(PopularArtists, QCoreApplication::translate("Melometa", "Popular artists"), ResourceType::Artist);
    lists.topSongs = emptyShelf(TopSongs, QCoreApplication::translate("Melometa", "Top songs"), ResourceType::Song);
    lists.popularAlbums =
        emptyShelf(PopularAlbums, QCoreApplication::translate("Melometa", "Top albums"), ResourceType::Album);
    lists.genreCharts =
        emptyShelf(GenreCharts, QCoreApplication::translate("Melometa", "Top charts"), ResourceType::Playlist);
    return lists;
}

QList<catalog::Shelf*> DailyLists::byCategory()
{
    return {&newSongs, &newReleases, &biggestHits, &popularArtists, &topSongs, &popularAlbums, &genreCharts};
}

QStringList DailyLists::countryCodes() const
{
    QStringList codes;
    for (const Country& each : countries) {
        codes.append(each.code);
    }
    return codes;
}

std::optional<catalog::Shelf> DailyLists::shelf(const QString& id) const
{
    for (const catalog::Shelf* own :
         {&newSongs, &newReleases, &biggestHits, &popularArtists, &topSongs, &popularAlbums, &genreCharts}) {
        if (own->id == id) {
            return *own;
        }
    }
    for (const QList<catalog::Shelf>* groups : {&genres, &decades}) {
        for (const catalog::Shelf& group : *groups) {
            if (group.id == id) {
                return group;
            }
        }
    }
    return std::nullopt;
}

Result<DailyLists> parseDailyLists(const QByteArray& payload)
{
    const QJsonObject root = QJsonDocument::fromJson(payload).object();
    if (root.value(QLatin1StringView("format")).toInt() != kFormat) {
        return Failure::of(FailureKind::InvalidResponse, QStringLiteral("unknown daily lists format"));
    }
    DailyLists lists = DailyLists::named();
    lists.newReleases.items = itemsOf(root.value(QLatin1StringView("newReleases")), releaseIn);
    lists.popularArtists.items = itemsOf(root.value(QLatin1StringView("artists")), artistIn);
    lists.topSongs.items = itemsOf(root.value(QLatin1StringView("topSongs")), songIn);
    lists.popularAlbums.items = itemsOf(root.value(QLatin1StringView("albums")), releaseIn);
    lists.genres = songGroupsOf(QStringLiteral("genre-"), root.value(QLatin1StringView("genres")));
    lists.decades = songGroupsOf(QStringLiteral("decade-"), root.value(QLatin1StringView("decades")));
    lists.countries = countriesOf(root.value(QLatin1StringView("countries")));
    if (lists.newReleases.items.isEmpty() && lists.popularArtists.items.isEmpty() && lists.topSongs.items.isEmpty()
        && lists.genres.isEmpty()) {
        return Failure::of(FailureKind::InvalidResponse, QStringLiteral("the daily lists are empty"));
    }
    return lists;
}

QString countryListsPath(const QString& dailyLists, const QString& country)
{
    const QFileInfo world(dailyLists);
    return world.dir().filePath(QStringLiteral("%1-%2.%3").arg(world.completeBaseName(), country, world.suffix()));
}

DailyListsStore::DailyListsStore(QString filePath, std::function<QString()> wantedCountry)
    : m_wantedCountry(std::move(wantedCountry))
    , m_world{.path = std::move(filePath)}
{
    m_worker.setMaxThreadCount(1);
}

DailyListsStore::~DailyListsStore()
{
    m_worker.clear();
    m_worker.waitForDone();
}

QFuture<Result<DailyLists>> DailyListsStore::load()
{
    return load(m_wantedCountry ? m_wantedCountry() : QString());
}

QFuture<Result<DailyLists>> DailyListsStore::load(const QString& country)
{
    return QtConcurrent::run(&m_worker, [this, country]() { return listsFor(country); });
}

Result<DailyLists> DailyListsStore::listsFor(const QString& country)
{
    Result<DailyLists> world = read(m_world);
    if (!world || !world.value().countryCodes().contains(country)) {
        return world;
    }
    if (const QString path = countryListsPath(m_world.path, country); m_country.path != path) {
        m_country = {.path = path};
    }
    const Result<DailyLists> own = read(m_country);
    if (!own) {
        return world;
    }

    DailyLists lists = world.value();
    lists.country = country;
    lists.newReleases = own.value().newReleases;
    lists.popularArtists = own.value().popularArtists;
    lists.topSongs = own.value().topSongs;
    for (catalog::Shelf* list : {&lists.newReleases, &lists.popularArtists, &lists.topSongs}) {
        list->country = country;
    }
    return lists;
}

Result<DailyLists> DailyListsStore::read(ReadFile& source)
{
    const QFileInfo info(source.path);
    if (!info.exists()) {
        return Failure::of(FailureKind::NotFound, QStringLiteral("no daily lists on this PC yet"));
    }
    if (source.lists && info.lastModified() == source.version) {
        return *source.lists;
    }
    QFile file(source.path);
    if (info.size() > MaxFileBytes || !file.open(QIODevice::ReadOnly)) {
        return Failure::of(FailureKind::Storage, QStringLiteral("the daily lists could not be opened"));
    }
    const QByteArray content = file.readAll();
    // Windows does not let an open file be replaced.
    file.close();
    Result<DailyLists> lists = parseDailyLists(content);
    if (lists) {
        source.lists = lists.value();
        source.version = info.lastModified();
        return lists;
    }
    // A broken new file does not take away the lists already read.
    return source.lists ? Result<DailyLists>(*source.lists) : lists;
}

} // namespace lmp::core::melometa
