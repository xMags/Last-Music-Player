#include "core/melometa/DailyLists.h"

#include "core/catalog/CatalogValues.h"
#include "core/melometa/MelometaIds.h"
#include "core/melometa/MelometaItems.h"
#include "core/melometa/SongList.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>
#include <QtConcurrent/QtConcurrentRun>

#include <utility>

namespace lmp::core::melometa {

namespace {

namespace values = catalog::catalog_values;

constexpr int kFormat = 1;
// More than Home or a "See all" page has use for.
constexpr qsizetype kLongestList = 200;
constexpr qsizetype kMostGenres = 24;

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

[[nodiscard]] catalog::Shelf shelfOf(const QString& id, const QString& title, catalog::ResourceType type,
                                     const QJsonValue& entries, ReadItem readItem)
{
    catalog::Shelf shelf;
    shelf.id = id;
    shelf.title = title;
    shelf.type = type;
    for (const QJsonValue& entry : entries.toArray()) {
        if (shelf.items.size() >= kLongestList) {
            break;
        }
        if (std::optional<catalog::CatalogItem> item = readItem(entry.toObject())) {
            shelf.items.append(std::move(*item));
        }
    }
    return shelf;
}

[[nodiscard]] QList<catalog::Shelf> genresOf(const QJsonValue& entries)
{
    QList<catalog::Shelf> genres;
    for (const QJsonValue& entry : entries.toArray()) {
        const QJsonObject object = entry.toObject();
        const QString id = values::text(object, "id");
        const QString name = values::text(object, "name");
        if (id.isEmpty() || name.isEmpty() || genres.size() >= kMostGenres) {
            continue;
        }
        catalog::Shelf genre = shelfOf(QStringLiteral("genre-") + id, name, catalog::ResourceType::Song,
                                       object.value(QLatin1StringView("songs")), songIn);
        if (!genre.items.isEmpty()) {
            genres.append(std::move(genre));
        }
    }
    return genres;
}

} // namespace

std::optional<catalog::Shelf> DailyLists::shelf(const QString& id) const
{
    for (const catalog::Shelf* own : {&newReleases, &popularArtists, &topSongs}) {
        if (own->id == id) {
            return *own;
        }
    }
    for (const catalog::Shelf& genre : genres) {
        if (genre.id == id) {
            return genre;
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
    DailyLists lists;
    lists.newReleases = shelfOf(DailyLists::NewReleases, QCoreApplication::translate("Melometa", "New releases"),
                                catalog::ResourceType::Album, root.value(QLatin1StringView("newReleases")), releaseIn);
    lists.popularArtists =
        shelfOf(DailyLists::PopularArtists, QCoreApplication::translate("Melometa", "Popular artists"),
                catalog::ResourceType::Artist, root.value(QLatin1StringView("artists")), artistIn);
    lists.topSongs = shelfOf(DailyLists::TopSongs, QCoreApplication::translate("Melometa", "Top songs worldwide"),
                             catalog::ResourceType::Song, root.value(QLatin1StringView("topSongs")), songIn);
    lists.genres = genresOf(root.value(QLatin1StringView("genres")));
    if (lists.newReleases.items.isEmpty() && lists.popularArtists.items.isEmpty() && lists.topSongs.items.isEmpty()
        && lists.genres.isEmpty()) {
        return Failure::of(FailureKind::InvalidResponse, QStringLiteral("the daily lists are empty"));
    }
    return lists;
}

DailyListsStore::DailyListsStore(QString filePath)
    : m_filePath(std::move(filePath))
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
    return QtConcurrent::run(&m_worker, [this]() { return read(); });
}

Result<DailyLists> DailyListsStore::read()
{
    const QFileInfo info(m_filePath);
    if (!info.exists()) {
        return Failure::of(FailureKind::NotFound, QStringLiteral("no daily lists on this PC yet"));
    }
    if (m_lists && info.lastModified() == m_readVersion) {
        return *m_lists;
    }
    QFile file(m_filePath);
    if (info.size() > MaxFileBytes || !file.open(QIODevice::ReadOnly)) {
        return Failure::of(FailureKind::Storage, QStringLiteral("the daily lists could not be opened"));
    }
    Result<DailyLists> lists = parseDailyLists(file.readAll());
    if (lists) {
        m_lists = lists.value();
        m_readVersion = info.lastModified();
        return lists;
    }
    // A broken new file does not take away the lists already read.
    return m_lists ? Result<DailyLists>(*m_lists) : lists;
}

} // namespace lmp::core::melometa
