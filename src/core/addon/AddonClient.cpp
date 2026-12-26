#include "core/addon/AddonClient.h"

#include <QJsonDocument>
#include <QJsonObject>

#include <optional>
#include <utility>

namespace lmp::core::addon {

namespace {

constexpr qint64 kMaxAnswerBytes = 256 * 1024;
// Several hundred songs or cards, each with a long cover address.
constexpr qint64 kMaxPageBytes = 4 * 1024 * 1024;
// 5,000 songs.
constexpr qint64 kMaxImportBytes = 16 * 1024 * 1024;
constexpr int kStatusBadRequest = 400;

[[nodiscard]] QByteArray bearer(const AddonConnection& connection)
{
    return QByteArrayLiteral("Bearer ") + connection.key.toUtf8();
}

[[nodiscard]] QString encoded(const QString& id)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(id));
}

[[nodiscard]] QString streamPath(const QString& songId)
{
    return QStringLiteral("/v1/stream/") + encoded(songId);
}

[[nodiscard]] QUrl keyedUrl(const AddonConnection& connection, const QString& path)
{
    return QUrl(connection.baseUrl + path + QStringLiteral("?access_token=") + encoded(connection.key),
                QUrl::StrictMode);
}

// QUrlQuery leaves a plus as it is, which servers read as a space.
void addValue(QUrlQuery& query, const QString& name, const QString& value)
{
    if (!value.isEmpty()) {
        query.addQueryItem(name, encoded(value));
    }
}

[[nodiscard]] QUrlQuery countryQuery(const QString& country)
{
    QUrlQuery query;
    addValue(query, QStringLiteral("country"), country);
    return query;
}

[[nodiscard]] QUrlQuery audienceQuery(const AddonAudience& audience)
{
    QUrlQuery query = countryQuery(audience.country);
    addValue(query, QStringLiteral("language"), audience.language);
    return query;
}

[[nodiscard]] QString pagePath(AddonItemKind kind)
{
    switch (kind) {
    case AddonItemKind::Album:
        return QStringLiteral("/v1/albums/");
    case AddonItemKind::Playlist:
        return QStringLiteral("/v1/playlists/");
    case AddonItemKind::Podcast:
        return QStringLiteral("/v1/podcasts/");
    case AddonItemKind::Artist:
        break;
    }
    return QStringLiteral("/v1/artists/");
}

[[nodiscard]] std::optional<catalog::Detail> parsePage(AddonItemKind kind, const QByteArray& body,
                                                       const AddonHost& host)
{
    switch (kind) {
    case AddonItemKind::Album:
        return parseAlbumPage(body, host);
    case AddonItemKind::Playlist:
        return parsePlaylistPage(body, host);
    case AddonItemKind::Podcast:
        return parsePodcastPage(body, host);
    case AddonItemKind::Artist:
        break;
    }
    return parseArtistPage(body, host);
}

[[nodiscard]] QByteArray radioRequest(const AddonRadioSeed& seed)
{
    QJsonObject body = songDetails(seed.song);
    if (seed.song.title.isEmpty()) {
        body.remove(QStringLiteral("title"));
    }
    if (!seed.songId.isEmpty()) {
        body.insert(QStringLiteral("songId"), seed.songId);
    }
    if (!seed.artistId.isEmpty()) {
        body.insert(QStringLiteral("artistId"), seed.artistId);
    }
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

[[nodiscard]] Failure unreadable(const QString& what)
{
    return Failure::of(FailureKind::InvalidResponse, QStringLiteral("unreadable addon ") + what);
}

// The answer as `parse` reads it. `what` names it in the log.
template <typename T, typename Parse>
[[nodiscard]] QFuture<Result<T>> readAs(QFuture<Result<net::HttpResponse>> answer, const QString& what, Parse parse)
{
    return answer.then([what, parse](const Result<net::HttpResponse>& response) -> Result<T> {
        if (!response) {
            return response.failure();
        }
        std::optional<T> value = parse(response.value().body);
        return value ? Result<T>(std::move(*value)) : unreadable(what);
    });
}

[[nodiscard]] AddonHost hostOf(const AddonConnection& connection)
{
    return {connection.addonId, connection.baseUrl};
}

[[nodiscard]] Result<void> withoutBody(const Result<net::HttpResponse>& response)
{
    return response ? Result<void>::success() : Result<void>(response.failure());
}

} // namespace

AddonClient::AddonClient(net::IHttpTransport& transport)
    : m_transport(transport)
{
}

QFuture<Result<AddonManifest>> AddonClient::manifest(const QString& baseUrl)
{
    return manifest(AddonConnection{{}, baseUrl, {}});
}

QFuture<Result<AddonManifest>> AddonClient::manifest(const AddonConnection& connection)
{
    return readAs<AddonManifest>(
        get(connection, QStringLiteral("/manifest"), {}, {ManifestTimeout, kMaxAnswerBytes}),
        QStringLiteral("manifest"),
        [baseUrl = connection.baseUrl](const QByteArray& body) { return parseManifest(body, baseUrl); });
}

QFuture<Result<void>> AddonClient::checkKey(const AddonConnection& connection)
{
    // The contract has no call just for this. A search for nothing is
    // refused as a bad request, but only once the key was accepted.
    return post(connection, QStringLiteral("/v1/match"), QByteArrayLiteral("{}"), {SearchTimeout, kMaxAnswerBytes})
        .then([](const Result<net::HttpResponse>& response) -> Result<void> {
            if (!response && response.failure().httpStatus == kStatusBadRequest) {
                return Result<void>::success();
            }
            if (!response && response.failure().kind == FailureKind::Forbidden) {
                Failure refused = response.failure();
                refused.kind = FailureKind::Unauthorized;
                return refused;
            }
            return withoutBody(response);
        });
}

QFuture<Result<QList<AddonSong>>> AddonClient::findSongs(const AddonConnection& connection, const Track& track)
{
    return readAs<QList<AddonSong>>(
        post(connection, QStringLiteral("/v1/match"), matchRequest(track), {SearchTimeout, kMaxAnswerBytes}),
        QStringLiteral("songs"), &parseSongs);
}

QFuture<Result<QList<AddonRow>>> AddonClient::homeRows(const AddonConnection& connection, const QString& country)
{
    return readAs<QList<AddonRow>>(
        get(connection, QStringLiteral("/v1/home"), countryQuery(country), {HomeTimeout, kMaxPageBytes}),
        QStringLiteral("rows"),
        [host = hostOf(connection)](const QByteArray& body) { return parseHomeRows(body, host); });
}

QFuture<Result<AddonMoods>> AddonClient::moods(const AddonConnection& connection, const AddonAudience& audience)
{
    return readAs<AddonMoods>(
        get(connection, QStringLiteral("/v1/moods"), audienceQuery(audience), {HomeTimeout, kMaxAnswerBytes}),
        QStringLiteral("moods"), &parseMoods);
}

QFuture<Result<AddonMoodPage>> AddonClient::moodPage(const AddonConnection& connection, const QString& id,
                                                     const AddonAudience& audience)
{
    return readAs<AddonMoodPage>(get(connection, QStringLiteral("/v1/moods/") + encoded(id), audienceQuery(audience),
                                     {PageTimeout, kMaxPageBytes}),
                                 QStringLiteral("mood page"), [host = hostOf(connection)](const QByteArray& body) {
                                     return parseMoodPage(body, host);
                                 });
}

QFuture<Result<AddonFindings>> AddonClient::search(const AddonConnection& connection, const QString& query,
                                                   const QString& country)
{
    QUrlQuery parameters = countryQuery(country);
    addValue(parameters, QStringLiteral("q"), query);
    return readAs<AddonFindings>(
        get(connection, QStringLiteral("/v1/search"), parameters, {SearchTimeout, kMaxPageBytes}),
        QStringLiteral("search"),
        [host = hostOf(connection)](const QByteArray& body) { return parseSearch(body, host); });
}

QFuture<Result<QStringList>> AddonClient::suggest(const AddonConnection& connection, const QString& typed,
                                                  const QString& country)
{
    QUrlQuery parameters = countryQuery(country);
    addValue(parameters, QStringLiteral("q"), typed);
    return readAs<QStringList>(
        get(connection, QStringLiteral("/v1/suggest"), parameters, {SuggestTimeout, kMaxAnswerBytes}),
        QStringLiteral("suggestions"), &parseSuggestions);
}

QFuture<Result<catalog::Detail>> AddonClient::page(const AddonConnection& connection, AddonItemKind kind,
                                                   const QString& id, const QString& country)
{
    return readAs<catalog::Detail>(
        get(connection, pagePath(kind) + encoded(id), countryQuery(country), {PageTimeout, kMaxPageBytes}),
        QStringLiteral("page"),
        [kind, host = hostOf(connection)](const QByteArray& body) { return parsePage(kind, body, host); });
}

QFuture<Result<QList<Track>>> AddonClient::radio(const AddonConnection& connection, const AddonRadioSeed& seed)
{
    return readAs<QList<Track>>(
        post(connection, QStringLiteral("/v1/radio"), radioRequest(seed), {PageTimeout, kMaxPageBytes}),
        QStringLiteral("radio"),
        [host = hostOf(connection)](const QByteArray& body) { return parseSongList(body, host); });
}

QFuture<Result<catalog::Detail>> AddonClient::importLink(const AddonConnection& connection, const QString& link)
{
    const QByteArray body =
        QJsonDocument(QJsonObject{{QStringLiteral("url"), link}}).toJson(QJsonDocument::Compact);
    return readAs<catalog::Detail>(
        post(connection, QStringLiteral("/v1/import"), body, {ImportTimeout, kMaxImportBytes}),
        QStringLiteral("import"),
        [host = hostOf(connection)](const QByteArray& answer) { return parsePlaylistPage(answer, host); });
}

QFuture<Result<AddonLyrics>> AddonClient::lyrics(const AddonConnection& connection, const Track& track,
                                                 const QString& songId)
{
    QJsonObject song = songDetails(track);
    if (!songId.isEmpty()) {
        song.insert(QStringLiteral("songId"), songId);
    }
    const QByteArray body = QJsonDocument(song).toJson(QJsonDocument::Compact);
    return readAs<AddonLyrics>(
        post(connection, QStringLiteral("/v1/lyrics"), body, {SearchTimeout, kMaxAnswerBytes}),
        QStringLiteral("lyrics"), &parseLyricsText);
}

QFuture<Result<QList<AddonSkip>>> AddonClient::skips(const AddonConnection& connection, const QString& songId)
{
    return readAs<QList<AddonSkip>>(
        get(connection, QStringLiteral("/v1/skips/") + encoded(songId), {}, {SearchTimeout, kMaxAnswerBytes}),
        QStringLiteral("skips"), &parseSkips);
}

QFuture<Result<QList<catalog::CatalogItem>>> AddonClient::podcasts(const AddonConnection& connection,
                                                                   const QString& country)
{
    return readAs<QList<catalog::CatalogItem>>(
        get(connection, QStringLiteral("/v1/podcasts"), countryQuery(country), {PageTimeout, kMaxPageBytes}),
        QStringLiteral("podcasts"),
        [host = hostOf(connection)](const QByteArray& body) { return parsePodcasts(body, host); });
}

QFuture<Result<QList<Track>>> AddonClient::stations(const AddonConnection& connection, const QString& name,
                                                    const QString& country)
{
    QUrlQuery query = countryQuery(country);
    addValue(query, QStringLiteral("q"), name);
    return readAs<QList<Track>>(
        get(connection, QStringLiteral("/v1/stations"), query, {PageTimeout, kMaxPageBytes}),
        QStringLiteral("stations"),
        [host = hostOf(connection)](const QByteArray& body) { return parseStations(body, host); });
}

QFuture<Result<void>> AddonClient::prepare(const AddonConnection& connection, const QString& songId)
{
    return post(connection, QStringLiteral("/v1/prepare/") + encoded(songId), {}, {SearchTimeout, kMaxAnswerBytes})
        .then(withoutBody);
}

QFuture<Result<void>> AddonClient::checkStream(const AddonConnection& connection, const QString& songId)
{
    net::HttpRequest request;
    request.url = QUrl(connection.baseUrl + streamPath(songId), QUrl::StrictMode);
    request.headers = {{"Authorization", bearer(connection)}};
    request.timeout = StreamTimeout;
    request.maxResponseBytes = kMaxAnswerBytes;
    request.headersOnly = true;
    return m_transport.send(request).then(withoutBody);
}

QUrl AddonClient::streamUrl(const AddonConnection& connection, const QString& songId)
{
    return keyedUrl(connection, streamPath(songId));
}

QUrl AddonClient::downloadUrl(const AddonConnection& connection, const QString& songId)
{
    return keyedUrl(connection, QStringLiteral("/v1/download/") + encoded(songId));
}

QFuture<Result<net::HttpResponse>> AddonClient::get(const AddonConnection& connection, const QString& path,
                                                    const QUrlQuery& query, const Limits& limits)
{
    net::HttpRequest request;
    request.url = QUrl(connection.baseUrl + path, QUrl::StrictMode);
    if (!query.isEmpty()) {
        request.url.setQuery(query);
    }
    request.headers = {{"Accept", "application/json"}};
    if (!connection.key.isEmpty()) {
        request.headers.append({"Authorization", bearer(connection)});
    }
    request.timeout = limits.timeout;
    request.maxResponseBytes = limits.maxBytes;
    return m_transport.send(request);
}

QFuture<Result<net::HttpResponse>> AddonClient::post(const AddonConnection& connection, const QString& path,
                                                     const QByteArray& jsonBody, const Limits& limits)
{
    net::HttpRequest request;
    request.method = net::HttpMethod::Post;
    request.url = QUrl(connection.baseUrl + path, QUrl::StrictMode);
    request.headers = {{"Authorization", bearer(connection)},
                       {"Accept", "application/json"},
                       {"Content-Type", "application/json"}};
    request.body = jsonBody;
    request.timeout = limits.timeout;
    request.maxResponseBytes = limits.maxBytes;
    return m_transport.send(request);
}

} // namespace lmp::core::addon
