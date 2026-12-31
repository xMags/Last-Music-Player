#include "core/catalog/SearchSuggestions.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <optional>
#include <utility>

namespace lmp::core::catalog {

namespace {

constexpr qsizetype kMatchedArtists = 2;
constexpr qsizetype kMatchedSongs = 4;
constexpr qsizetype kMatchedAlbums = 2;

[[nodiscard]] QString textOf(const QJsonObject& object, QLatin1StringView key)
{
    return object.value(key).toString().trimmed();
}

[[nodiscard]] std::optional<SuggestedSearch> suggestedSearch(const QJsonObject& entry)
{
    const QString words = textOf(entry, QLatin1StringView("searchTerm"));
    if (words.isEmpty()) {
        return std::nullopt;
    }
    const QString shown = textOf(entry, QLatin1StringView("displayTerm"));
    return SuggestedSearch{.words = words, .shown = shown.isEmpty() ? words : shown};
}

[[nodiscard]] std::optional<CatalogItem> suggestedMatch(const QJsonObject& content, const SourceTags& tags)
{
    const bool hasName = !textOf(content, QLatin1StringView("title")).isEmpty()
        || !textOf(content, QLatin1StringView("name")).isEmpty();
    if (!hasName) {
        return std::nullopt;
    }
    std::optional<CatalogItem> item = parseCatalogItem(content, tags);
    const bool isSilentSong = item && item->type == ResourceType::Song && !item->track;
    return isSilentSong ? std::nullopt : item;
}

[[nodiscard]] QString identityOf(const CatalogItem& item)
{
    const QString id = item.catalogId.isEmpty() ? item.externalPlaylistId + item.title : item.catalogId;
    return resourceTypeName(item.type) + QLatin1Char(':') + id;
}

// Only the first of the same thing stays.
[[nodiscard]] QList<CatalogItem> eachOnce(const QList<CatalogItem>& items)
{
    QList<CatalogItem> kept;
    QSet<QString> seen;
    for (const CatalogItem& item : items) {
        const QString identity = identityOf(item);
        if (!seen.contains(identity)) {
            seen.insert(identity);
            kept.append(item);
        }
    }
    return kept;
}

} // namespace

Result<SearchSuggestions> parseSearchSuggestions(const QByteArray& payload, const SourceTags& tags)
{
    const QJsonValue entries =
        QJsonDocument::fromJson(payload).object().value(QLatin1StringView("suggestions"));
    if (!entries.isArray()) {
        return Failure::of(FailureKind::InvalidResponse, QStringLiteral("No suggestions."));
    }

    SearchSuggestions suggestions;
    QSet<QString> shownSearches;
    for (const QJsonValue& value : entries.toArray()) {
        const QJsonObject entry = value.toObject();
        const QString kind = textOf(entry, QLatin1StringView("kind"));
        if (kind == QLatin1StringView("terms")) {
            const std::optional<SuggestedSearch> search = suggestedSearch(entry);
            if (search && !shownSearches.contains(search->shown.toLower())) {
                shownSearches.insert(search->shown.toLower());
                suggestions.searches.append(*search);
            }
        } else if (kind == QLatin1StringView("topResults")) {
            const QJsonObject content = entry.value(QLatin1StringView("content")).toObject();
            if (const std::optional<CatalogItem> match = suggestedMatch(content, tags)) {
                suggestions.matches.append(*match);
            }
        }
    }
    suggestions.matches = eachOnce(suggestions.matches);
    return suggestions;
}

QList<CatalogItem> bestMatches(const SearchAll& found)
{
    QList<CatalogItem> matches;
    if (found.topItem) {
        matches.append(*found.topItem);
    } else if (found.topSongIndex >= 0 && found.topSongIndex < found.songs.size()) {
        matches.append(songCard(found.songs.at(found.topSongIndex)));
    }
    matches.append(found.artists.mid(0, kMatchedArtists));
    for (const Track& song : found.songs.mid(0, kMatchedSongs)) {
        matches.append(songCard(song));
    }
    matches.append(found.albums.mid(0, kMatchedAlbums));
    matches.append(found.playlists);
    return eachOnce(matches);
}

} // namespace lmp::core::catalog
