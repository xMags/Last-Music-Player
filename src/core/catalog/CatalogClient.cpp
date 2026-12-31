#include "core/catalog/CatalogClient.h"

#include "core/account/AccountClient.h"
#include "core/catalog/CatalogDetailParser.h"
#include "core/catalog/CatalogParser.h"
#include "core/catalog/ServiceBroadcasts.h"
#include "core/share/ShareLinks.h"

#include <QJsonDocument>
#include <QUrl>

#include <chrono>

#include <algorithm>
#include <optional>
#include <utility>

namespace lmp::core::catalog {

namespace {

constexpr QLatin1StringView kWholeWorld{"world"};
constexpr int kSuggestionCount = 10;
constexpr QLatin1StringView kSearchGroups{"&apart=videos,podcasts,stations"};

[[nodiscard]] QFuture<Result<QByteArray>> refused(const QString& detail)
{
    return QtFuture::makeReadyValueFuture(Result<QByteArray>(Failure::of(FailureKind::Unknown, detail)));
}

[[nodiscard]] QString encoded(const QString& value)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(value));
}

// "key=value&..." with every key and value percent-encoded, in order.
[[nodiscard]] QString queryText(const QList<std::pair<QString, QString>>& items)
{
    QString text;
    for (const auto& [key, value] : items) {
        if (!text.isEmpty()) {
            text.append(QLatin1Char('&'));
        }
        text.append(encoded(key) + QLatin1Char('=') + encoded(value));
    }
    return text;
}

[[nodiscard]] QString identityText(const QUrlQuery& query)
{
    QList<std::pair<QString, QString>> items;
    for (const auto& [key, value] : query.queryItems(QUrl::FullyDecoded)) {
        items.append({key, value});
    }
    return queryText(items);
}

// "country=us", or "country=world" for an empty one.
[[nodiscard]] QString countryText(const QString& country)
{
    return QStringLiteral("country=") + (country.isEmpty() ? QString(kWholeWorld) : encoded(country));
}

} // namespace

QString artistSectionView(ArtistSection section)
{
    return section == ArtistSection::Albums ? QStringLiteral("full-albums") : artistSectionId(section);
}

CatalogClient::CatalogClient(account::AccountClient& client, std::function<QString()> chosenCountry)
    : m_client(client)
    , m_chosenCountry(std::move(chosenCountry))
{
}

bool CatalogClient::asksBuiltInService() const
{
    return !m_client.server();
}

std::optional<QString> CatalogClient::country() const
{
    const std::optional<account::AccountServer>& server = m_client.server();
    if (!m_chosenCountry || !server || !server->hasFeature(account::features::Countries)) {
        return std::nullopt;
    }
    return m_chosenCountry();
}

QFuture<Result<QByteArray>> CatalogClient::get(const QString& bearer, const QString& pathAndQuery)
{
    const std::optional<QString> chosen = country();
    if (!chosen) {
        return send(bearer, pathAndQuery);
    }
    const QLatin1Char separator(pathAndQuery.contains(QLatin1Char('?')) ? '&' : '?');
    return send(bearer, pathAndQuery + separator + countryText(*chosen));
}

QFuture<Result<QByteArray>> CatalogClient::send(const QString& bearer, const QString& pathAndQuery,
                                                net::HttpMethod method, const QByteArray& jsonBody)
{
    account::AccountCall call;
    call.method = method;
    call.jsonBody = jsonBody;
    call.pathAndQuery = pathAndQuery;
    call.bearerSession = bearer;
    return m_client.send(call).then([](const Result<net::HttpResponse>& response) -> Result<QByteArray> {
        if (!response) {
            return response.failure();
        }
        return response.value().body;
    });
}

QFuture<Result<QByteArray>> CatalogClient::regions(const QString& bearer)
{
    return get(bearer, QStringLiteral("/v1/music/catalog/storefronts"));
}

QFuture<Result<QByteArray>> CatalogClient::discovery(const QString& bearer, const QString& region)
{
    const std::optional<QString> code = normalizeRegionCode(region);
    if (!code) {
        return refused(QStringLiteral("Invalid music region."));
    }
    return get(bearer, QStringLiteral("/v1/music/catalog/discovery?storefront=") + *code
                           + QStringLiteral("&includeCityChartGroups=true"));
}

QFuture<Result<QByteArray>> CatalogClient::chart(const QString& bearer, const ChartRef& chart, int offset, int limit)
{
    if (!isValidChartRef(chart)) {
        return refused(QStringLiteral("Invalid catalog chart."));
    }
    QList<std::pair<QString, QString>> items{
        {QStringLiteral("storefront"), chart.region},
        {QStringLiteral("type"), resourceTypePlural(chart.resourceType)},
        {QStringLiteral("limit"), QString::number(std::clamp(limit, 1, 100))},
    };
    if (chart.kind == ChartKind::City) {
        items.append({QStringLiteral("cityId"), chart.id});
    } else if (chart.kind == ChartKind::Genre) {
        items.append({QStringLiteral("genreId"), chart.id});
    }
    if (offset > 0) {
        items.append({QStringLiteral("offset"), QString::number(offset)});
    }
    return get(bearer, QStringLiteral("/v1/music/catalog/charts?") + queryText(items));
}

QFuture<Result<QByteArray>> CatalogClient::detail(const QString& bearer, const QString& region, ResourceType type,
                                                  const QString& catalogId)
{
    const std::optional<QString> code = normalizeRegionCode(region);
    const QString id = catalogId.trimmed();
    if (!code || type == ResourceType::Unknown || id.isEmpty()) {
        return refused(QStringLiteral("Invalid catalog page."));
    }
    return get(bearer, QStringLiteral("/v1/music/catalog/") + resourceTypePlural(type) + QLatin1Char('/') + encoded(id)
                           + QStringLiteral("?storefront=") + *code);
}

QFuture<Result<QByteArray>> CatalogClient::catalogArtistSection(const QString& bearer, const QString& region,
                                                                const QString& artistId, ArtistSection section,
                                                                int offset, int limit)
{
    const std::optional<QString> code = normalizeRegionCode(region);
    const QString id = artistId.trimmed();
    if (!code || id.isEmpty()) {
        return refused(QStringLiteral("Invalid artist section."));
    }
    QString path = QStringLiteral("/v1/music/catalog/artists/") + encoded(id) + QStringLiteral("/view/")
        + artistSectionView(section) + QStringLiteral("?storefront=") + *code + QStringLiteral("&limit=")
        + QString::number(std::clamp(limit, 1, 100));
    if (offset > 0) {
        path += QStringLiteral("&offset=") + QString::number(offset);
    }
    return get(bearer, path);
}

QFuture<Result<QByteArray>> CatalogClient::providerArtist(const QString& bearer,
                                                          const account::LibraryArtistIdentity& identity)
{
    const std::optional<QUrlQuery> query = detailIdentityQuery(identity);
    if (!query) {
        return refused(QStringLiteral("This artist cannot be opened."));
    }
    return get(bearer, QStringLiteral("/v1/music/catalog/artists/detail?") + identityText(*query));
}

QFuture<Result<QByteArray>> CatalogClient::providerArtistSection(const QString& bearer,
                                                                 const account::LibraryArtistIdentity& identity,
                                                                 ArtistSection section)
{
    const std::optional<QUrlQuery> query = detailIdentityQuery(identity);
    if (!query) {
        return refused(QStringLiteral("This artist cannot be opened."));
    }
    return get(bearer, QStringLiteral("/v1/music/catalog/artists/detail/view/") + artistSectionId(section)
                           + QLatin1Char('?') + identityText(*query) + QStringLiteral("&limit=")
                           + QString::number(ProviderSectionLimit));
}

QFuture<Result<QByteArray>> CatalogClient::providerAlbum(const QString& bearer,
                                                         const account::LibraryArtistIdentity& identity,
                                                         const QString& artist)
{
    const std::optional<QUrlQuery> query = detailIdentityQuery(identity, artist);
    if (!query) {
        return refused(QStringLiteral("This album cannot be opened."));
    }
    return get(bearer, QStringLiteral("/v1/music/catalog/albums/detail?") + identityText(*query));
}

QFuture<Result<QByteArray>> CatalogClient::relatedAlbums(const QString& bearer, const QString& region,
                                                         const account::LibraryArtistIdentity& identity,
                                                         const QString& artist)
{
    const std::optional<QString> code = normalizeRegionCode(region);
    std::optional<QUrlQuery> query = detailIdentityQuery(identity, artist);
    if (!code || !query) {
        return refused(QStringLiteral("This album cannot be looked up."));
    }
    query->addQueryItem(QStringLiteral("storefront"), *code);
    return get(bearer, QStringLiteral("/v1/music/catalog/albums/more?") + identityText(*query));
}

QFuture<Result<QByteArray>> CatalogClient::externalPlaylist(const QString& bearer, const QString& id,
                                                            const SourceTags& tags)
{
    if (!tags.isPlaylistPageId(id)) {
        return refused(QStringLiteral("Invalid playlist."));
    }
    return get(bearer, QStringLiteral("/v1/music/catalog/playlists/detail?id=") + encoded(id));
}

QFuture<Result<QByteArray>> CatalogClient::newReleases(const QString& bearer, const QString& region,
                                                       NewReleasesKind kind, int offset)
{
    const std::optional<QString> code = normalizeRegionCode(region);
    if (!code || offset < 0) {
        return refused(QStringLiteral("Invalid new releases page."));
    }
    const QList<std::pair<QString, QString>> items{
        {QStringLiteral("storefront"), *code},
        {QStringLiteral("kind"), kind == NewReleasesKind::Songs ? QStringLiteral("songs") : QStringLiteral("albums")},
        {QStringLiteral("offset"), QString::number(offset)},
        {QStringLiteral("limit"), QString::number(NewReleasesPage)},
    };
    return get(bearer, QStringLiteral("/v1/music/catalog/new-releases?") + queryText(items));
}

QFuture<Result<QByteArray>> CatalogClient::shelf(const QString& bearer, const QString& region, const QString& id,
                                                 int offset, int limit)
{
    const std::optional<QString> code = normalizeRegionCode(region);
    if (!code || !isValidShelfId(id) || offset < 0) {
        return refused(QStringLiteral("Invalid shelf."));
    }
    const QList<std::pair<QString, QString>> items{
        {QStringLiteral("storefront"), *code},
        {QStringLiteral("offset"), QString::number(offset)},
        {QStringLiteral("limit"), QString::number(std::clamp(limit, 1, 100))},
    };
    return get(bearer, QStringLiteral("/v1/music/catalog/shelves/") + id + QLatin1Char('?') + queryText(items));
}

QFuture<Result<QByteArray>> CatalogClient::resolveArtist(const QString& bearer, const QString& region,
                                                         const QString& name)
{
    const std::optional<QString> code = normalizeRegionCode(region);
    const QString trimmed = name.trimmed();
    if (!code || trimmed.isEmpty()) {
        return refused(QStringLiteral("Invalid artist."));
    }
    return get(bearer, QStringLiteral("/v1/music/catalog/artists/resolve?storefront=") + *code + QStringLiteral("&name=")
                           + encoded(trimmed));
}

QFuture<Result<QByteArray>> CatalogClient::songAlbum(const QString& bearer, const QString& region,
                                                     const QUrlQuery& fields)
{
    const std::optional<QString> code = normalizeRegionCode(region);
    if (!code || (!fields.hasQueryItem(QStringLiteral("title")) && !fields.hasQueryItem(QStringLiteral("catalogId"))
                  && !fields.hasQueryItem(QStringLiteral("sourceUrl")))) {
        return refused(QStringLiteral("Invalid song."));
    }
    QList<std::pair<QString, QString>> items{{QStringLiteral("storefront"), *code}};
    for (const auto& [key, value] : fields.queryItems(QUrl::FullyDecoded)) {
        items.append({key, value});
    }
    return get(bearer, QStringLiteral("/v1/music/catalog/songs/album?") + queryText(items));
}

QFuture<Result<QByteArray>> CatalogClient::inferLanguages(const QString& bearer)
{
    account::AccountCall call;
    call.method = net::HttpMethod::Post;
    call.pathAndQuery = QStringLiteral("/v1/music/preferences/languages/infer");
    call.bearerSession = bearer;
    call.timeout = std::chrono::seconds(30);
    return m_client.send(call).then([](const Result<net::HttpResponse>& response) -> Result<QByteArray> {
        if (!response) {
            return response.failure();
        }
        return response.value().body;
    });
}

QFuture<Result<QByteArray>> CatalogClient::saveLanguages(const QString& bearer, const QJsonObject& setting)
{
    account::AccountCall call;
    call.method = net::HttpMethod::Put;
    call.pathAndQuery = QStringLiteral("/v1/music/preferences");
    call.bearerSession = bearer;
    call.jsonBody = QJsonDocument(QJsonObject{{QStringLiteral("contentLanguages"), setting}}).toJson(QJsonDocument::Compact);
    return m_client.send(call).then([](const Result<net::HttpResponse>& response) -> Result<QByteArray> {
        if (!response) {
            return response.failure();
        }
        return response.value().body;
    });
}

QFuture<Result<QByteArray>> CatalogClient::artistFollow(const QString& bearer,
                                                       const account::LibraryArtistIdentity& identity)
{
    const QString provider = identity.provider.trimmed();
    const QString catalogId = identity.catalogId.trimmed();
    const QString sourceUrl = identity.sourceUrl.trimmed();
    if (provider.isEmpty() || (catalogId.isEmpty() && sourceUrl.isEmpty())) {
        return refused(QStringLiteral("this artist cannot be followed"));
    }
    QList<std::pair<QString, QString>> items{{QStringLiteral("provider"), provider},
                                             {QStringLiteral("name"), identity.name.trimmed()}};
    if (!catalogId.isEmpty()) {
        items.append({QStringLiteral("catalogId"), catalogId});
    }
    if (!sourceUrl.isEmpty()) {
        items.append({QStringLiteral("sourceUrl"), sourceUrl});
    }
    return get(bearer, QStringLiteral("/v1/music/artist-follow?") + queryText(items));
}

QFuture<Result<QByteArray>> CatalogClient::search(const QString& bearer, const QString& query)
{
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) {
        return refused(QStringLiteral("Empty search."));
    }
    return get(bearer, QStringLiteral("/v1/music/search?q=") + encoded(trimmed));
}

QFuture<Result<QByteArray>> CatalogClient::sharedItem(const QString& bearer, const QString& code)
{
    if (!share::isShareCode(code)) {
        return refused(QStringLiteral("Invalid share link."));
    }
    return get(bearer, QStringLiteral("/v1/music/shares/") + code);
}

QFuture<Result<QByteArray>> CatalogClient::related(const QString& bearer, const QString& sourceUrl,
                                                   const QString& sourceReference)
{
    const QString link = sourceUrl.trimmed();
    if (link.isEmpty()) {
        return refused(QStringLiteral("This song has no link."));
    }
    const QString reference = sourceReference.trimmed();
    return get(bearer, QStringLiteral("/v1/music/related?")
                           + (reference.isEmpty() ? queryText({{QStringLiteral("sourceUrl"), link}})
                                                  : queryText({{QStringLiteral("sourceRef"), reference}})));
}

QFuture<Result<QByteArray>> CatalogClient::searchAll(const QString& bearer, const QString& query, const SourceTags& tags)
{
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) {
        return refused(QStringLiteral("Empty search."));
    }
    const std::optional<account::AccountServer>& server = m_client.server();
    const bool isGrouped = server && server->hasFeature(account::features::SearchGroups);
    // Without their names the service leaves out what these sources have.
    const QStringList sources = asksBuiltInService() ? tags.uploads + tags.plan : QStringList();
    return get(bearer, QStringLiteral("/v1/music/search/all?q=") + encoded(trimmed)
                           + (isGrouped ? QString(kSearchGroups) : QString())
                           + (sources.isEmpty() ? QString()
                                                : QStringLiteral("&sources=") + sources.join(QLatin1Char(','))));
}

QFuture<Result<QByteArray>> CatalogClient::suggestions(const QString& bearer, const QString& region,
                                                       const QString& words)
{
    const std::optional<QString> code = normalizeRegionCode(region);
    const QString trimmed = words.trimmed();
    if (!code || trimmed.isEmpty()) {
        return refused(QStringLiteral("Nothing to suggest."));
    }
    return get(bearer, QStringLiteral("/v1/music/catalog/suggestions?storefront=%1&limit=%2&q=")
                               .arg(*code)
                               .arg(kSuggestionCount)
                           + encoded(trimmed));
}

QFuture<Result<QByteArray>> CatalogClient::podcasts(const QString& bearer, const QString& country,
                                                    const QString& topic)
{
    const QString path =
        asksBuiltInService() ? QStringLiteral("/v1/music/podcasts/popular?") : QStringLiteral("/v1/music/podcasts?");
    const QString topicText = topic.isEmpty() ? QString() : QStringLiteral("&topic=") + encoded(topic);
    return send(bearer, path + countryText(country) + topicText);
}

QFuture<Result<QByteArray>> CatalogClient::stations(const QString& bearer, const QString& country)
{
    return send(bearer, QStringLiteral("/v1/music/stations?") + countryText(country));
}

QFuture<Result<QByteArray>> CatalogClient::stationsNamed(const QString& bearer, const QString& name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return refused(QStringLiteral("Empty search."));
    }
    const QString path =
        asksBuiltInService() ? QStringLiteral("/v1/music/stations/search?") : QStringLiteral("/v1/music/stations?");
    return send(bearer, path + queryText({{QStringLiteral("q"), trimmed}}));
}

QFuture<Result<QByteArray>> CatalogClient::podcastsNamed(const QString& bearer, const QString& name,
                                                         const QString& country)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return refused(QStringLiteral("Empty search."));
    }
    return send(bearer, QStringLiteral("/v1/music/podcasts/search?")
                            + queryText({{QStringLiteral("q"), trimmed}, {QStringLiteral("country"), country}}));
}

QFuture<Result<QByteArray>> CatalogClient::podcast(const QString& bearer, const QString& id, int offset, int limit)
{
    return send(bearer, QStringLiteral("/v1/music/podcasts/shows/") + encoded(id)
                            + QStringLiteral("?offset=%1&limit=%2").arg(offset).arg(limit));
}

QFuture<Result<QByteArray>> CatalogClient::newEpisodes(const QString& bearer)
{
    return send(bearer, QStringLiteral("/v1/music/podcasts/new"));
}

QFuture<Result<QByteArray>> CatalogClient::podcastLibrary(const QString& bearer)
{
    return send(bearer, QStringLiteral("/v1/music/library/podcasts"));
}

QFuture<Result<QByteArray>> CatalogClient::followPodcast(const QString& bearer, const QString& id,
                                                         const QByteArray& jsonBody)
{
    return send(bearer, QStringLiteral("/v1/music/library/podcasts/") + encoded(id), net::HttpMethod::Put, jsonBody);
}

QFuture<Result<QByteArray>> CatalogClient::unfollowPodcast(const QString& bearer, const QString& id)
{
    return send(bearer, QStringLiteral("/v1/music/library/podcasts/") + encoded(id), net::HttpMethod::Delete);
}

QFuture<Result<QByteArray>> CatalogClient::saveEpisodePlace(const QString& bearer, const QString& id,
                                                            const QByteArray& jsonBody)
{
    return send(bearer, QStringLiteral("/v1/music/library/episodes/") + encoded(id), net::HttpMethod::Put, jsonBody);
}

QFuture<Result<QByteArray>> CatalogClient::broadcastAddress(const QString& bearer, const ServiceBroadcast& broadcast)
{
    const bool isStation = broadcast.kind == ServiceBroadcast::Kind::Station;
    const QString folder =
        isStation ? QStringLiteral("/v1/music/stations/") : QStringLiteral("/v1/music/podcasts/episodes/");
    return send(bearer, folder + encoded(broadcast.id) + QStringLiteral("/address"));
}

QFuture<Result<QByteArray>> CatalogClient::mood(const QString& bearer, const QString& region, const QString& id)
{
    return tilePlaylists(bearer, region, QLatin1StringView("moods"), id);
}

QFuture<Result<QByteArray>> CatalogClient::decade(const QString& bearer, const QString& region,
                                                  const QString& firstYear)
{
    return tilePlaylists(bearer, region, QLatin1StringView("decades"), firstYear);
}

QFuture<Result<QByteArray>> CatalogClient::tilePlaylists(const QString& bearer, const QString& region,
                                                         QLatin1StringView kind, const QString& id)
{
    const std::optional<QString> code = normalizeRegionCode(region);
    const QString trimmed = id.trimmed();
    if (!code || trimmed.isEmpty()) {
        return refused(QStringLiteral("Invalid list."));
    }
    return get(bearer, QStringLiteral("/v1/music/catalog/") + kind + QLatin1Char('/') + encoded(trimmed)
                           + QStringLiteral("?storefront=") + *code);
}

QFuture<Result<QByteArray>> CatalogClient::countries(const QString& bearer)
{
    return get(bearer, QStringLiteral("/v1/music/catalog/world"));
}

QFuture<Result<QByteArray>> CatalogClient::countryMusic(const QString& bearer, const QString& country)
{
    const std::optional<QString> code = normalizeRegionCode(country);
    if (!code) {
        return refused(QStringLiteral("Invalid country."));
    }
    return get(bearer, QStringLiteral("/v1/music/catalog/world/") + *code);
}

QFuture<Result<QByteArray>> CatalogClient::skips(const QString& bearer, const QString& sourceUrl)
{
    const QString link = sourceUrl.trimmed();
    if (link.isEmpty()) {
        return refused(QStringLiteral("This song has no link."));
    }
    return send(bearer, QStringLiteral("/v1/music/skips?sourceUrl=") + encoded(link));
}

} // namespace lmp::core::catalog
