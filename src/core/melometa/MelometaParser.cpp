#include "core/melometa/MelometaParser.h"

#include "core/catalog/CatalogValues.h"
#include "core/melometa/MelometaIds.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLatin1StringView>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>
#include <optional>
#include <utility>

namespace lmp::core::melometa {

namespace {

namespace values = catalog::catalog_values;

// MusicBrainz scores a search result from 0 to 100.
constexpr int kLowestSearchScore = 70;
constexpr qsizetype kGenresShown = 3;
constexpr qsizetype kLongestAuthor = 80;

[[nodiscard]] Failure unreadable(const char* what)
{
    return Failure::of(FailureKind::InvalidResponse, QStringLiteral("unreadable answer: ") + QLatin1StringView(what));
}

[[nodiscard]] std::optional<QJsonObject> objectOf(const QByteArray& payload)
{
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    return document.isObject() ? std::optional(document.object()) : std::nullopt;
}

[[nodiscard]] QString idIn(const QJsonObject& object, const char* key)
{
    const QString id = values::text(object, key).toLower();
    return isMusicBrainzId(id) ? id : QString();
}

struct Credit {
    QString name;
    QString firstArtistId;
};

// "Daft Punk feat. Pharrell Williams", put together from its parts.
[[nodiscard]] Credit creditOf(const QJsonObject& object)
{
    Credit credit;
    for (const QJsonValue& part : object.value(QLatin1StringView("artist-credit")).toArray()) {
        const QJsonObject entry = part.toObject();
        // Joined as sent: the phrase carries its own spaces.
        credit.name += values::text(entry, "name") + entry.value(QLatin1StringView("joinphrase")).toString();
        if (credit.firstArtistId.isEmpty()) {
            credit.firstArtistId = idIn(entry.value(QLatin1StringView("artist")).toObject(), "id");
        }
    }
    credit.name = credit.name.trimmed();
    return credit;
}

[[nodiscard]] catalog::ReleaseKind releaseKindOf(const QJsonObject& group)
{
    const QString type = values::text(group, "primary-type");
    if (type == QLatin1StringView("Single")) {
        return catalog::ReleaseKind::Single;
    }
    return type == QLatin1StringView("EP") ? catalog::ReleaseKind::Ep : catalog::ReleaseKind::None;
}

[[nodiscard]] std::optional<ReleaseGroup> releaseGroupOf(const QJsonObject& object)
{
    ReleaseGroup group;
    group.id = idIn(object, "id");
    group.title = values::text(object, "title");
    if (group.id.isEmpty() || group.title.isEmpty()) {
        return std::nullopt;
    }
    group.artistName = creditOf(object).name;
    group.firstReleaseDate = values::text(object, "first-release-date");
    group.kind = releaseKindOf(object);
    return group;
}

[[nodiscard]] bool isStudioRelease(const QJsonObject& group)
{
    const QString type = values::text(group, "primary-type");
    const bool music = type == QLatin1StringView("Album") || type == QLatin1StringView("EP")
        || type == QLatin1StringView("Single");
    return music && group.value(QLatin1StringView("secondary-types")).toArray().isEmpty();
}

[[nodiscard]] Track trackOnRelease(const QJsonObject& entry, const ListedSong& release)
{
    const QJsonObject recording = entry.value(QLatin1StringView("recording")).toObject();
    ListedSong song = release;
    song.recordingId = idIn(recording, "id");
    song.title = values::textOr(entry, "title", values::text(recording, "title"));
    const Credit own = creditOf(recording);
    if (!own.name.isEmpty()) {
        song.artistName = own.name;
        song.artistId = own.firstArtistId;
    }
    const double length = entry.value(QLatin1StringView("length")).toDouble(
        recording.value(QLatin1StringView("length")).toDouble());
    constexpr double longestMs = 24.0 * 60 * 60 * 1000;
    return trackOf(song, length > 0 && length < longestMs ? static_cast<qint64>(length) : 0);
}

[[nodiscard]] std::optional<catalog::Detail> releaseDetail(const QJsonObject& release)
{
    ListedSong common;
    common.albumReleaseId = idIn(release, "id");
    common.albumTitle = values::text(release, "title");
    if (common.albumReleaseId.isEmpty() || common.albumTitle.isEmpty()) {
        return std::nullopt;
    }
    const Credit credit = creditOf(release);
    common.artistName = credit.name;
    common.artistId = credit.firstArtistId;

    const QJsonObject groupObject = release.value(QLatin1StringView("release-group")).toObject();
    const std::optional<ReleaseGroup> group = releaseGroupOf(groupObject);
    const bool hasOwnCover =
        release.value(QLatin1StringView("cover-art-archive")).toObject().value(QLatin1StringView("front")).toBool();
    common.coverUrl = hasOwnCover || !group ? releaseCoverUrl(common.albumReleaseId) : releaseGroupCoverUrl(group->id);

    catalog::Detail detail;
    detail.item = releaseItem({.releaseId = common.albumReleaseId,
                               .title = common.albumTitle,
                               .artistId = common.artistId,
                               .artistName = common.artistName,
                               .coverUrl = common.coverUrl});
    // Every edition of an album is one album to the listener's library.
    if (group) {
        detail.item.sourceUrl = releaseGroupUrl(group->id);
    }
    detail.item.releaseKind = releaseKindOf(groupObject);
    detail.item.releaseDate =
        group && !group->firstReleaseDate.isEmpty() ? group->firstReleaseDate : values::text(release, "date");
    for (const QJsonValue& medium : release.value(QLatin1StringView("media")).toArray()) {
        for (const QJsonValue& entry : medium.toObject().value(QLatin1StringView("tracks")).toArray()) {
            Track track = trackOnRelease(entry.toObject(), common);
            if (!track.sourceUrl.isEmpty() && !track.title.isEmpty()) {
                detail.tracks.append(std::move(track));
            }
        }
    }
    detail.item.trackCount = static_cast<int>(detail.tracks.size());
    return detail;
}

[[nodiscard]] QString withoutMarkup(const QString& html)
{
    static const QRegularExpression tags(QStringLiteral("<[^>]*>"));
    QString text = html;
    text.remove(tags);
    // The few entities Commons puts in an author's name.
    text.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    text.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    text.replace(QStringLiteral("&#039;"), QStringLiteral("'"));
    text.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    return text.simplified();
}

} // namespace

Result<QList<Track>> parseSongSearch(const QByteArray& payload)
{
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    if (!document.isArray()) {
        return unreadable("song search");
    }
    QList<Track> songs;
    for (const QJsonValue& entry : document.array()) {
        const QJsonObject object = entry.toObject();
        ListedSong song;
        song.recordingId = idIn(object, "recording_mbid");
        song.title = values::text(object, "recording_name");
        song.artistName = values::text(object, "artist_credit_name");
        if (song.recordingId.isEmpty() || song.title.isEmpty() || song.artistName.isEmpty()) {
            continue;
        }
        song.albumReleaseId = idIn(object, "release_mbid");
        song.albumTitle = values::text(object, "release_name");
        song.coverUrl = releaseCoverUrl(song.albumReleaseId);
        songs.append(trackOf(song));
    }
    return songs;
}

Result<QList<catalog::CatalogItem>> parseArtistSearch(const QByteArray& payload)
{
    const std::optional<QJsonObject> root = objectOf(payload);
    if (!root || !root->value(QLatin1StringView("artists")).isArray()) {
        return unreadable("artist search");
    }
    QList<catalog::CatalogItem> artists;
    for (const QJsonValue& entry : root->value(QLatin1StringView("artists")).toArray()) {
        const QJsonObject artist = entry.toObject();
        const QString id = idIn(artist, "id");
        const QString name = values::text(artist, "name");
        if (!id.isEmpty() && !name.isEmpty() && artist.value(QLatin1StringView("score")).toInt() >= kLowestSearchScore) {
            artists.append(artistItem(id, name));
        }
    }
    return artists;
}

Result<QList<ReleaseGroup>> parseAlbumSearch(const QByteArray& payload)
{
    const std::optional<QJsonObject> root = objectOf(payload);
    if (!root || !root->value(QLatin1StringView("release-groups")).isArray()) {
        return unreadable("album search");
    }
    QList<ReleaseGroup> groups;
    for (const QJsonValue& entry : root->value(QLatin1StringView("release-groups")).toArray()) {
        const QJsonObject object = entry.toObject();
        std::optional<ReleaseGroup> group = releaseGroupOf(object);
        if (group && object.value(QLatin1StringView("score")).toInt() >= kLowestSearchScore) {
            groups.append(std::move(*group));
        }
    }
    return groups;
}

Result<QList<ReleaseGroup>> parseArtistReleases(const QByteArray& payload)
{
    const std::optional<QJsonObject> root = objectOf(payload);
    if (!root || !root->value(QLatin1StringView("release-groups")).isArray()) {
        return unreadable("artist releases");
    }
    QList<ReleaseGroup> groups;
    for (const QJsonValue& entry : root->value(QLatin1StringView("release-groups")).toArray()) {
        const QJsonObject object = entry.toObject();
        std::optional<ReleaseGroup> group = isStudioRelease(object) ? releaseGroupOf(object) : std::nullopt;
        if (group) {
            groups.append(std::move(*group));
        }
    }
    // Newest first; the undated ones, which nobody is waiting for, last.
    std::stable_sort(groups.begin(), groups.end(), [](const ReleaseGroup& a, const ReleaseGroup& b) {
        return a.firstReleaseDate > b.firstReleaseDate;
    });
    return groups;
}

Result<ArtistFacts> parseArtistFacts(const QByteArray& payload)
{
    const std::optional<QJsonObject> root = objectOf(payload);
    ArtistFacts facts;
    if (root) {
        facts.id = idIn(*root, "id");
        facts.name = values::text(*root, "name");
    }
    if (facts.id.isEmpty() || facts.name.isEmpty()) {
        return unreadable("artist");
    }

    QList<std::pair<int, QString>> genres;
    for (const QJsonValue& entry : root->value(QLatin1StringView("genres")).toArray()) {
        const QJsonObject genre = entry.toObject();
        const QString name = values::text(genre, "name");
        if (!name.isEmpty()) {
            genres.append({genre.value(QLatin1StringView("count")).toInt(), name});
        }
    }
    std::stable_sort(genres.begin(), genres.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& [count, name] : genres.mid(0, kGenresShown)) {
        facts.genres.append(name.at(0).toUpper() + name.mid(1));
    }

    static const QRegularExpression entity(QStringLiteral(R"(\Ahttps?://www\.wikidata\.org/wiki/(Q[0-9]{1,12})\z)"));
    for (const QJsonValue& entry : root->value(QLatin1StringView("relations")).toArray()) {
        const QString address = values::text(entry.toObject().value(QLatin1StringView("url")).toObject(), "resource");
        const QRegularExpressionMatch match = entity.match(address);
        if (match.hasMatch()) {
            facts.wikidataId = match.captured(1);
            break;
        }
    }
    return facts;
}

Result<catalog::Detail> parseRelease(const QByteArray& payload)
{
    const std::optional<QJsonObject> root = objectOf(payload);
    std::optional<catalog::Detail> detail = root ? releaseDetail(*root) : std::nullopt;
    if (!detail) {
        return unreadable("release");
    }
    return std::move(*detail);
}

Result<catalog::Detail> parseReleasesOfGroup(const QByteArray& payload)
{
    const std::optional<QJsonObject> root = objectOf(payload);
    if (!root || !root->value(QLatin1StringView("releases")).isArray()) {
        return unreadable("releases");
    }
    std::optional<catalog::Detail> chosen;
    std::pair<bool, QString> chosenOrder;
    for (const QJsonValue& entry : root->value(QLatin1StringView("releases")).toArray()) {
        const QJsonObject release = entry.toObject();
        // Official ones first, then by date with the undated ones last.
        const std::pair<bool, QString> order{values::text(release, "status") != QLatin1StringView("Official"),
                                             values::textOr(release, "date", QStringLiteral("9999"))};
        std::optional<catalog::Detail> detail = releaseDetail(release);
        if (detail && !detail->tracks.isEmpty() && (!chosen || order < chosenOrder)) {
            chosen = std::move(detail);
            chosenOrder = order;
        }
    }
    if (!chosen) {
        return Failure::of(FailureKind::NotFound, QStringLiteral("no release of this album lists its songs"));
    }
    return std::move(*chosen);
}

Result<QList<catalog::CatalogItem>> parseSimilarArtists(const QByteArray& payload, qsizetype limit)
{
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    if (!document.isArray()) {
        return unreadable("similar artists");
    }
    QList<catalog::CatalogItem> artists;
    for (const QJsonValue& entry : document.array()) {
        const QString id = idIn(entry.toObject(), "artist_mbid");
        const QString name = values::text(entry.toObject(), "name");
        if (id.isEmpty() || name.isEmpty()) {
            continue;
        }
        artists.append(artistItem(id, name));
        if (artists.size() >= limit) {
            break;
        }
    }
    return artists;
}

Result<ArtistSources> parseArtistSources(const QByteArray& payload, const QString& wikidataId,
                                         const QStringList& languages)
{
    const std::optional<QJsonObject> root = objectOf(payload);
    const QJsonObject entity =
        root ? root->value(QLatin1StringView("entities")).toObject().value(wikidataId).toObject() : QJsonObject();
    if (entity.isEmpty()) {
        return unreadable("artist sources");
    }

    ArtistSources sources;
    // P18: the entity's picture.
    const QJsonArray pictures =
        entity.value(QLatin1StringView("claims")).toObject().value(QLatin1StringView("P18")).toArray();
    if (!pictures.isEmpty()) {
        const QJsonObject statement = pictures.first().toObject().value(QLatin1StringView("mainsnak")).toObject();
        sources.photoFile = values::text(statement.value(QLatin1StringView("datavalue")).toObject(), "value");
    }
    const QJsonObject articles = entity.value(QLatin1StringView("sitelinks")).toObject();
    for (const QString& language : languages) {
        const QString title = values::text(articles.value(language + QLatin1StringView("wiki")).toObject(), "title");
        if (!title.isEmpty()) {
            sources.articleLanguage = language;
            sources.articleTitle = title;
            break;
        }
    }
    return sources;
}

Result<Article> parseArticle(const QByteArray& payload)
{
    const std::optional<QJsonObject> root = objectOf(payload);
    Article article;
    // "disambiguation" pages list names instead of telling about one.
    if (root && values::text(*root, "type") == QLatin1StringView("standard")) {
        article.text = values::text(*root, "extract");
        article.url = values::text(root->value(QLatin1StringView("content_urls"))
                                       .toObject()
                                       .value(QLatin1StringView("desktop"))
                                       .toObject(),
                                   "page");
    }
    const QUrl url(article.url, QUrl::StrictMode);
    const bool onWikipedia = url.scheme() == QLatin1StringView("https")
        && url.host().endsWith(QLatin1StringView(".wikipedia.org"));
    if (article.text.isEmpty() || !onWikipedia) {
        return unreadable("article");
    }
    return article;
}

Result<Photo> parsePhoto(const QByteArray& payload)
{
    const std::optional<QJsonObject> root = objectOf(payload);
    const QJsonObject pages = root
        ? root->value(QLatin1StringView("query")).toObject().value(QLatin1StringView("pages")).toObject()
        : QJsonObject();
    const QJsonObject info = pages.isEmpty()
        ? QJsonObject()
        : pages.begin()->toObject().value(QLatin1StringView("imageinfo")).toArray().first().toObject();
    const QJsonObject credits = info.value(QLatin1StringView("extmetadata")).toObject();
    const auto credit = [&credits](QLatin1StringView key) {
        return withoutMarkup(values::text(credits.value(key).toObject(), "value"));
    };

    Photo photo;
    QUrl url(values::text(info, "thumburl"), QUrl::StrictMode);
    // Counting parameters; the picture is the same without them.
    url.setQuery(QString());
    photo.url = url.toString();
    photo.author = credit(QLatin1StringView("Artist")).left(kLongestAuthor);
    photo.license = credit(QLatin1StringView("LicenseShortName"));
    if (url.scheme() != QLatin1StringView("https") || photo.license.isEmpty()) {
        return unreadable("photo");
    }
    return photo;
}

} // namespace lmp::core::melometa
