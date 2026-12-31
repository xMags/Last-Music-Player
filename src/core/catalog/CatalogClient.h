#pragma once

#include "core/account/LibraryArtistContract.h"
#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"
#include "core/net/HttpMessage.h"

#include <QByteArray>
#include <QFuture>
#include <QString>
#include <QJsonObject>
#include <QUrlQuery>

#include <functional>
#include <optional>

namespace lmp::core::account {
class AccountClient;
}

// The catalogue's calls on the account service. Every call goes through
// AccountClient::send, so it reaches the configured API origin only, with the
// session given, and every value in a path or query is percent-encoded.
// Answers come back as sent; core/catalog's parsers read them. A call whose
// input is invalid sends nothing and fails with Unknown.
//
// Holds no state; the AccountClient must outlive it. GUI thread only, but
// futures finish on the transport's thread.
namespace lmp::core::catalog {

// How many items a chart's first page and its later pages ask for.
inline constexpr int ChartFirstPage = 100;
inline constexpr int CatalogMorePage = 50;
// A New Songs or New Albums page.
inline constexpr int NewReleasesPage = 20;
// A provider artist section read in full.
inline constexpr int ProviderSectionLimit = 100;
// The episodes of a podcast that come at a time.
inline constexpr int EpisodesPage = 50;

struct ServiceBroadcast;

enum class NewReleasesKind {
    Songs,
    Albums,
};

class CatalogClient final {
public:
    // `chosenCountry` gives the country picked in this app: two lowercase
    // letters, or empty for the whole world. It is asked only for a server
    // that takes one (features::Countries), whose answers are then for it.
    explicit CatalogClient(account::AccountClient& client, std::function<QString()> chosenCountry = {});

    // The built-in service answers, not a server the user chose.
    [[nodiscard]] bool asksBuiltInService() const;
    // The country the answers are for; nothing where the server decides.
    [[nodiscard]] std::optional<QString> country() const;

    // GET /v1/music/catalog/storefronts
    [[nodiscard]] QFuture<Result<QByteArray>> regions(const QString& bearer);
    // GET /v1/music/catalog/discovery?storefront=<region>&includeCityChartGroups=true
    [[nodiscard]] QFuture<Result<QByteArray>> discovery(const QString& bearer, const QString& region);
    // GET /v1/music/catalog/charts?storefront&type=<type>s&limit[&cityId|&genreId][&offset]
    // `limit` is held to 1..100; an offset of 0 or less is left out.
    [[nodiscard]] QFuture<Result<QByteArray>> chart(const QString& bearer, const ChartRef& chart, int offset, int limit);
    // GET /v1/music/catalog/<type>s/<id>?storefront=<region>
    [[nodiscard]] QFuture<Result<QByteArray>> detail(const QString& bearer, const QString& region, ResourceType type,
                                                     const QString& catalogId);
    // GET /v1/music/catalog/artists/<id>/view/<view>?storefront&limit[&offset]
    [[nodiscard]] QFuture<Result<QByteArray>> catalogArtistSection(const QString& bearer, const QString& region,
                                                                   const QString& artistId, ArtistSection section,
                                                                   int offset, int limit);
    // GET /v1/music/catalog/artists/detail?<one identity>
    [[nodiscard]] QFuture<Result<QByteArray>> providerArtist(const QString& bearer,
                                                             const account::LibraryArtistIdentity& identity);
    // GET /v1/music/catalog/artists/detail/view/<section>?<one identity>&limit=100
    [[nodiscard]] QFuture<Result<QByteArray>> providerArtistSection(const QString& bearer,
                                                                    const account::LibraryArtistIdentity& identity,
                                                                    ArtistSection section);
    // GET /v1/music/catalog/albums/detail?<one identity>[&artist]
    [[nodiscard]] QFuture<Result<QByteArray>> providerAlbum(const QString& bearer,
                                                            const account::LibraryArtistIdentity& identity,
                                                            const QString& artist);
    // GET /v1/music/catalog/albums/more?<one identity>[&artist]&storefront
    [[nodiscard]] QFuture<Result<QByteArray>> relatedAlbums(const QString& bearer, const QString& region,
                                                            const account::LibraryArtistIdentity& identity,
                                                            const QString& artist);
    // GET /v1/music/catalog/playlists/detail?id=<playlist page id>
    [[nodiscard]] QFuture<Result<QByteArray>> externalPlaylist(const QString& bearer, const QString& id,
                                                               const SourceTags& tags);
    // GET /v1/music/catalog/new-releases?storefront&kind&offset&limit=20
    [[nodiscard]] QFuture<Result<QByteArray>> newReleases(const QString& bearer, const QString& region,
                                                          NewReleasesKind kind, int offset);
    // GET /v1/music/catalog/shelves/<id>?storefront&offset&limit: a discovery
    // shelf in full, for one that says it has more.
    [[nodiscard]] QFuture<Result<QByteArray>> shelf(const QString& bearer, const QString& region, const QString& id,
                                                    int offset, int limit);
    // GET /v1/music/catalog/artists/resolve?storefront&name
    [[nodiscard]] QFuture<Result<QByteArray>> resolveArtist(const QString& bearer, const QString& region,
                                                            const QString& name);
    // GET /v1/music/catalog/songs/album?storefront&<song fields>: the album a
    // song belongs to. `fields` holds the song's non-empty fields.
    [[nodiscard]] QFuture<Result<QByteArray>> songAlbum(const QString& bearer, const QString& region,
                                                        const QUrlQuery& fields);
    // POST /v1/music/preferences/languages/infer: detects the account's
    // languages from its listening (rate limited; can take seconds).
    [[nodiscard]] QFuture<Result<QByteArray>> inferLanguages(const QString& bearer);
    // PUT /v1/music/preferences {"contentLanguages": <setting>}: the answer
    // is the stored preferences.
    [[nodiscard]] QFuture<Result<QByteArray>> saveLanguages(const QString& bearer, const QJsonObject& setting);
    // GET /v1/music/artist-follow?provider&name[&catalogId][&sourceUrl]: the
    // listener's view of an artist page's artist ({"artist": ...} or none).
    // Without a provider, or without both a catalogue id and an address,
    // nothing is sent.
    [[nodiscard]] QFuture<Result<QByteArray>> artistFollow(const QString& bearer,
                                                           const account::LibraryArtistIdentity& identity);
    // GET /v1/music/search?q=
    [[nodiscard]] QFuture<Result<QByteArray>> search(const QString& bearer, const QString& query);
    // The item behind a share link, by its code.
    [[nodiscard]] QFuture<Result<QByteArray>> sharedItem(const QString& bearer, const QString& code);
    // Songs like the one at `sourceUrl`; its reference stands in for the link.
    [[nodiscard]] QFuture<Result<QByteArray>> related(const QString& bearer, const QString& sourceUrl,
                                                      const QString& sourceReference);
    // GET /v1/music/search/all?q=[&apart=videos,podcasts,stations][&sources=]:
    // the built-in service is told which other sources' pages the app opens.
    [[nodiscard]] QFuture<Result<QByteArray>> searchAll(const QString& bearer, const QString& query,
                                                        const SourceTags& tags);
    // GET /v1/music/catalog/suggestions?storefront&q&limit: what the words may be on their way to.
    [[nodiscard]] QFuture<Result<QByteArray>> suggestions(const QString& bearer, const QString& region,
                                                          const QString& words);
    // GET /v1/music/podcasts?country: what a country listens to; the whole
    // world with an empty one. The built-in service has
    // /v1/music/podcasts/popular?country[&topic], for a country only.
    [[nodiscard]] QFuture<Result<QByteArray>> podcasts(const QString& bearer, const QString& country,
                                                       const QString& topic);
    // GET /v1/music/stations?country
    [[nodiscard]] QFuture<Result<QByteArray>> stations(const QString& bearer, const QString& country);
    // GET /v1/music/stations?q=: stations of any country. The built-in
    // service has /v1/music/stations/search?q=.
    [[nodiscard]] QFuture<Result<QByteArray>> stationsNamed(const QString& bearer, const QString& name);
    // The built-in service only.
    // GET /v1/music/podcasts/search?q&country
    [[nodiscard]] QFuture<Result<QByteArray>> podcastsNamed(const QString& bearer, const QString& name,
                                                            const QString& country);
    // GET /v1/music/podcasts/shows/<id>?offset&limit: a podcast and its episodes.
    [[nodiscard]] QFuture<Result<QByteArray>> podcast(const QString& bearer, const QString& id, int offset, int limit);
    // GET /v1/music/podcasts/new: the newest episodes of the followed podcasts.
    [[nodiscard]] QFuture<Result<QByteArray>> newEpisodes(const QString& bearer);
    // GET /v1/music/library/podcasts: what the account follows, and its places.
    [[nodiscard]] QFuture<Result<QByteArray>> podcastLibrary(const QString& bearer);
    // PUT /v1/music/library/podcasts/<id>, or DELETE without a body. Both
    // answer with the library.
    [[nodiscard]] QFuture<Result<QByteArray>> followPodcast(const QString& bearer, const QString& id,
                                                            const QByteArray& jsonBody);
    [[nodiscard]] QFuture<Result<QByteArray>> unfollowPodcast(const QString& bearer, const QString& id);
    // PUT /v1/music/library/episodes/<id>: where the listener is in it.
    [[nodiscard]] QFuture<Result<QByteArray>> saveEpisodePlace(const QString& bearer, const QString& id,
                                                               const QByteArray& jsonBody);
    // GET /v1/music/stations/<id>/address or /v1/music/podcasts/episodes/<id>/address:
    // where it plays from now.
    [[nodiscard]] QFuture<Result<QByteArray>> broadcastAddress(const QString& bearer,
                                                               const ServiceBroadcast& broadcast);
    // GET /v1/music/catalog/moods/<id>?storefront=: the playlists behind a
    // mood's or genre's tile that leads to playlists.
    [[nodiscard]] QFuture<Result<QByteArray>> mood(const QString& bearer, const QString& region, const QString& id);
    // GET /v1/music/catalog/decades/<first year>?storefront=
    [[nodiscard]] QFuture<Result<QByteArray>> decade(const QString& bearer, const QString& region,
                                                     const QString& firstYear);
    // GET /v1/music/catalog/world: every country with a page of its own.
    [[nodiscard]] QFuture<Result<QByteArray>> countries(const QString& bearer);
    // GET /v1/music/catalog/world/<country>
    [[nodiscard]] QFuture<Result<QByteArray>> countryMusic(const QString& bearer, const QString& country);
    // GET /v1/music/skips?sourceUrl=
    [[nodiscard]] QFuture<Result<QByteArray>> skips(const QString& bearer, const QString& sourceUrl);

private:
    // What a tile of `kind` ("moods", "decades") leads to.
    [[nodiscard]] QFuture<Result<QByteArray>> tilePlaylists(const QString& bearer, const QString& region,
                                                            QLatin1StringView kind, const QString& id);
    // For the country picked in this app, where the server takes one.
    [[nodiscard]] QFuture<Result<QByteArray>> get(const QString& bearer, const QString& pathAndQuery);
    [[nodiscard]] QFuture<Result<QByteArray>> send(const QString& bearer, const QString& pathAndQuery,
                                                   net::HttpMethod method = net::HttpMethod::Get,
                                                   const QByteArray& jsonBody = {});

    account::AccountClient& m_client;
    std::function<QString()> m_chosenCountry;
};

// The view name the service uses for an artist section ("full-albums" for
// albums).
[[nodiscard]] QString artistSectionView(ArtistSection section);

} // namespace lmp::core::catalog
