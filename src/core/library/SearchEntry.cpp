#include "core/library/SearchEntry.h"

#include "core/model/CatalogSourceKey.h"

#include <QLatin1StringView>

namespace lmp::core {

namespace {

using account::LibraryArtistIdentity;
using catalog::CatalogItem;
using catalog::ResourceType;

constexpr QLatin1StringView kKind{"kind"};
constexpr QLatin1StringView kWords{"words"};
constexpr QLatin1StringView kSong{"song"};
constexpr QLatin1StringView kOnline{"online"};
constexpr QLatin1StringView kLibrary{"library"};
constexpr QLatin1StringView kTitle{"title"};
constexpr QLatin1StringView kSubtitle{"subtitle"};
constexpr QLatin1StringView kArtworkUrl{"artworkUrl"};
constexpr QLatin1StringView kCatalogId{"catalogId"};
constexpr QLatin1StringView kSourceUrl{"sourceUrl"};
constexpr QLatin1StringView kType{"type"};
constexpr QLatin1StringView kPlaylistPage{"playlistPage"};
constexpr QLatin1StringView kArtistTarget{"artist"};
constexpr QLatin1StringView kAlbumTarget{"album"};
constexpr QLatin1StringView kPageKind{"pageKind"};
constexpr QLatin1StringView kPageKey{"pageKey"};
constexpr QLatin1StringView kArtworkId{"artworkId"};

[[nodiscard]] QString textOf(const QJsonObject& object, QLatin1StringView key)
{
    return object.value(key).toString();
}

[[nodiscard]] QJsonObject identityToJson(const LibraryArtistIdentity& identity)
{
    return {{kCatalogId, identity.catalogId},
            {kSourceUrl, identity.sourceUrl},
            {QStringLiteral("name"), identity.name},
            {QStringLiteral("provider"), identity.provider}};
}

[[nodiscard]] LibraryArtistIdentity identityFromJson(const QJsonObject& object)
{
    return {.catalogId = textOf(object, kCatalogId),
            .sourceUrl = textOf(object, kSourceUrl),
            .name = textOf(object, QLatin1StringView("name")),
            .provider = textOf(object, QLatin1StringView("provider"))};
}

[[nodiscard]] QJsonObject itemToJson(const CatalogItem& item)
{
    QJsonObject object{{kType, catalog::resourceTypeName(item.type)},
                       {kCatalogId, item.catalogId},
                       {kTitle, item.title},
                       {kSubtitle, item.subtitle},
                       {kArtworkUrl, item.artworkUrl},
                       {kSourceUrl, item.sourceUrl},
                       {kPlaylistPage, item.externalPlaylistId}};
    if (item.artistTarget) {
        QJsonObject target = identityToJson(item.artistTarget->identity);
        target.insert(QStringLiteral("firstId"), item.artistTarget->catalogArtistId);
        object.insert(kArtistTarget, target);
    }
    if (item.collectionTarget) {
        object.insert(kAlbumTarget, identityToJson(*item.collectionTarget));
    }
    return object;
}

[[nodiscard]] CatalogItem itemFromJson(const QJsonObject& object)
{
    CatalogItem item;
    item.type = catalog::parseResourceType(textOf(object, kType));
    item.catalogId = textOf(object, kCatalogId);
    item.title = textOf(object, kTitle);
    item.subtitle = textOf(object, kSubtitle);
    item.artworkUrl = textOf(object, kArtworkUrl);
    item.sourceUrl = textOf(object, kSourceUrl);
    item.externalPlaylistId = textOf(object, kPlaylistPage);
    if (const QJsonObject target = object.value(kArtistTarget).toObject(); !target.isEmpty()) {
        item.artistTarget = catalog::ArtistPageTarget{.identity = identityFromJson(target),
                                                      .catalogArtistId = textOf(target, QLatin1StringView("firstId"))};
    }
    if (const QJsonObject target = object.value(kAlbumTarget).toObject(); !target.isEmpty()) {
        item.collectionTarget = identityFromJson(target);
    }
    return item;
}

[[nodiscard]] QJsonObject pageToJson(const LibraryPage& page)
{
    return {{kPageKind, page.kind},     {kPageKey, page.key},           {kTitle, page.title},
            {kSubtitle, page.subtitle}, {kArtworkUrl, page.artworkUrl}, {kArtworkId, page.artworkId}};
}

[[nodiscard]] LibraryPage pageFromJson(const QJsonObject& object)
{
    return {.kind = textOf(object, kPageKind),
            .key = textOf(object, kPageKey),
            .title = textOf(object, kTitle),
            .subtitle = textOf(object, kSubtitle),
            .artworkUrl = textOf(object, kArtworkUrl),
            .artworkId = textOf(object, kArtworkId)};
}

} // namespace

SearchEntry SearchEntry::ofWords(const QString& words, const QString& shown)
{
    SearchEntry entry;
    entry.words = words.trimmed();
    entry.shownWords = shown.isEmpty() ? entry.words : shown;
    return entry;
}

SearchEntry SearchEntry::ofSong(const Track& song)
{
    SearchEntry entry;
    entry.kind = Kind::Song;
    entry.song = song;
    return entry;
}

SearchEntry SearchEntry::ofItem(const catalog::CatalogItem& item)
{
    if (item.track) {
        return ofSong(*item.track);
    }
    SearchEntry entry;
    entry.kind = Kind::Online;
    entry.item = item;
    return entry;
}

SearchEntry SearchEntry::ofPage(const LibraryPage& page)
{
    SearchEntry entry;
    entry.kind = Kind::Library;
    entry.page = page;
    return entry;
}

QString SearchEntry::key() const
{
    switch (kind) {
    case Kind::Words:
        return QStringLiteral("words:") + words.toLower();
    case Kind::Song:
        return QStringLiteral("song:") + catalogSourceKey(song);
    case Kind::Online: {
        const QString id = item.catalogId.isEmpty() ? item.externalPlaylistId + item.title : item.catalogId;
        return QStringLiteral("online:") + catalog::resourceTypeName(item.type) + QLatin1Char(':') + id;
    }
    case Kind::Library:
        return QStringLiteral("library:") + page.kind + QLatin1Char(':') + page.key;
    }
    return {};
}

bool SearchEntry::isOnThisPc() const
{
    return kind == Kind::Words || (kind == Kind::Song && !song.isRemote());
}

QJsonObject SearchEntry::toJson() const
{
    switch (kind) {
    case Kind::Words:
        return {{kKind, kWords}, {kWords, words}};
    case Kind::Song:
        return {{kKind, kSong}, {kSong, song.toSnapshotJson()}};
    case Kind::Online:
        return {{kKind, kOnline}, {kOnline, itemToJson(item)}};
    case Kind::Library:
        return {{kKind, kLibrary}, {kLibrary, pageToJson(page)}};
    }
    return {};
}

std::optional<SearchEntry> SearchEntry::fromJson(const QJsonObject& object)
{
    const QString kind = textOf(object, kKind);
    if (kind == kWords) {
        const SearchEntry entry = ofWords(textOf(object, kWords));
        return entry.words.isEmpty() ? std::nullopt : std::optional(entry);
    }
    if (kind == kSong) {
        const SearchEntry entry = ofSong(Track::fromSnapshotJson(object.value(kSong).toObject()));
        const bool isPlayable = !entry.song.title.isEmpty() && !catalogSourceKey(entry.song).isEmpty();
        return isPlayable ? std::optional(entry) : std::nullopt;
    }
    if (kind == kOnline) {
        const CatalogItem item = itemFromJson(object.value(kOnline).toObject());
        const bool isPage = item.type != ResourceType::Unknown && item.type != ResourceType::Song;
        return isPage && !item.title.isEmpty() ? std::optional(ofItem(item)) : std::nullopt;
    }
    if (kind == kLibrary) {
        const LibraryPage page = pageFromJson(object.value(kLibrary).toObject());
        return page.kind.isEmpty() || page.key.isEmpty() ? std::nullopt : std::optional(ofPage(page));
    }
    return std::nullopt;
}

} // namespace lmp::core
