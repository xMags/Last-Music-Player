#include "ui/catalog/CatalogRoutes.h"

#include "core/addon/AddonItemIdentity.h"
#include "core/home/ServedHome.h"

#include <QMap>

namespace lmp::ui::catalog_routes {

namespace catalog = core::catalog;

namespace {

[[nodiscard]] QMap<QString, QString> identityParams(const core::account::LibraryArtistIdentity& identity)
{
    QMap<QString, QString> params{{QStringLiteral("provider"), identity.provider},
                                  {QStringLiteral("name"), identity.name}};
    if (!identity.catalogId.isEmpty()) {
        params.insert(QStringLiteral("catalogId"), identity.catalogId);
    }
    if (!identity.sourceUrl.isEmpty()) {
        params.insert(QStringLiteral("sourceUrl"), identity.sourceUrl);
    }
    return params;
}

} // namespace

std::optional<Route> routeForItem(const catalog::CatalogItem& item)
{
    switch (item.type) {
    case catalog::ResourceType::Song:
    case catalog::ResourceType::Unknown:
        return std::nullopt;
    case catalog::ResourceType::Album:
        if (item.collectionTarget) {
            return routeForAlbumIdentity(*item.collectionTarget, {});
        }
        return Route(Route::Kind::CatalogDetail, {{QStringLiteral("type"), QStringLiteral("album")},
                                                  {QStringLiteral("id"), item.catalogId},
                                                  {QStringLiteral("title"), item.title}});
    case catalog::ResourceType::Playlist:
        if (item.collectionTarget) {
            return routeForAlbumIdentity(*item.collectionTarget, {});
        }
        if (!item.externalPlaylistId.isEmpty()) {
            return Route(Route::Kind::ExternalPlaylist,
                         {{QStringLiteral("id"), item.externalPlaylistId}, {QStringLiteral("title"), item.title}});
        }
        return item.leadsTo != catalog::PlaylistGroup::None ? routeForServedTile(item)
                                                            : routeForPlaylist(item.catalogId, item.title);
    case catalog::ResourceType::Artist:
        if (item.artistTarget) {
            QMap<QString, QString> params = identityParams(item.artistTarget->identity);
            if (!item.artistTarget->catalogArtistId.isEmpty()) {
                params.insert(QStringLiteral("catalogArtistId"), item.artistTarget->catalogArtistId);
            }
            params.insert(QStringLiteral("title"), item.title);
            return Route(Route::Kind::SourceArtist, params);
        }
        return Route(Route::Kind::CatalogDetail, {{QStringLiteral("type"), QStringLiteral("artist")},
                                                  {QStringLiteral("id"), item.catalogId},
                                                  {QStringLiteral("title"), item.title}});
    }
    return std::nullopt;
}

core::account::LibraryArtistIdentity albumIdentityOf(const catalog::CatalogItem& album)
{
    if (album.collectionTarget) {
        return *album.collectionTarget;
    }
    return {album.catalogId, album.sourceUrl, album.title, {}};
}

Route routeForPlaylist(const QString& catalogId, const QString& title)
{
    return Route(Route::Kind::CatalogDetail, {{QStringLiteral("type"), QStringLiteral("playlist")},
                                              {QStringLiteral("id"), catalogId},
                                              {QStringLiteral("title"), title}});
}

Route routeForChart(const catalog::ChartRef& chart)
{
    return Route(Route::Kind::Chart, {{QStringLiteral("region"), chart.region},
                                      {QStringLiteral("kind"), catalog::chartKindName(chart.kind)},
                                      {QStringLiteral("id"), chart.id},
                                      {QStringLiteral("type"), catalog::resourceTypeName(chart.resourceType)}});
}

std::optional<catalog::ChartRef> chartFromRoute(const Route& route)
{
    const catalog::ChartRef chart{route.param(QStringLiteral("region")),
                                  catalog::parseChartKind(route.param(QStringLiteral("kind"))),
                                  route.param(QStringLiteral("id")),
                                  catalog::parseResourceType(route.param(QStringLiteral("type")))};
    return catalog::isValidChartRef(chart) ? std::optional(chart) : std::nullopt;
}

Route routeForAlbumIdentity(const core::account::LibraryArtistIdentity& identity, const QString& artist)
{
    QMap<QString, QString> params = identityParams(identity);
    if (!artist.isEmpty()) {
        params.insert(QStringLiteral("artist"), artist);
    }
    params.insert(QStringLiteral("title"), identity.name);
    const std::optional<core::addon::AddonItemIdentity> item = core::addon::addonItemIdentity(identity);
    const bool isPodcast = item && item->kind == core::addon::AddonItemKind::Podcast;
    return Route(isPodcast ? Route::Kind::Podcast : Route::Kind::SourceAlbum, params);
}

core::account::LibraryArtistIdentity identityFromRoute(const Route& route)
{
    return core::account::LibraryArtistIdentity{route.param(QStringLiteral("catalogId")),
                                                 route.param(QStringLiteral("sourceUrl")),
                                                 route.param(QStringLiteral("name")),
                                                 route.param(QStringLiteral("provider"))};
}

core::account::LibraryArtistIdentity artistIdentityOf(const core::Track& song, const catalog::SourceTags& tags)
{
    if (const std::optional<core::account::LibraryArtistIdentity> artist = core::addon::addonArtistOf(song)) {
        return *artist;
    }
    const QString primaryName = song.primaryArtistName.trimmed();
    const QString primaryId = song.primaryArtistCatalogId.trimmed();
    QString provider = song.sourceTag.trimmed();
    if (provider.isEmpty() && !tags.stream.isEmpty()) {
        provider = tags.stream.first();
    }
    return {.catalogId = primaryId.isEmpty() ? song.artistCatalogId.trimmed() : primaryId,
            .sourceUrl = {},
            .name = primaryName.isEmpty() ? song.artist.trimmed() : primaryName,
            .provider = provider};
}

Route routeForArtistSection(const catalog::ArtistPageTarget& artist, const ArtistSectionLook& look)
{
    QMap<QString, QString> params = identityParams(artist.identity);
    params.insert(QStringLiteral("section"), look.section);
    params.insert(QStringLiteral("title"), look.title);
    params.insert(QStringLiteral("artistName"), look.artistName);
    if (!artist.catalogArtistId.isEmpty()) {
        params.insert(QStringLiteral("catalogArtistId"), artist.catalogArtistId);
    }
    return Route(Route::Kind::ArtistSection, params);
}

Route routeFindingAlbum(const core::Track& track)
{
    return Route(Route::Kind::SourceAlbum,
                 {{QStringLiteral("finding"), QStringLiteral("1")},
                  {QStringLiteral("provider"), track.sourceTag},
                  {QStringLiteral("catalogId"), track.catalogId},
                  {QStringLiteral("sourceUrl"), track.sourceUrl},
                  {QStringLiteral("title"), track.title},
                  {QStringLiteral("artist"), track.artist},
                  {QStringLiteral("album"), track.album},
                  {QStringLiteral("albumCatalogId"), track.albumCatalogId},
                  {QStringLiteral("durationMs"),
                   track.durationSeconds > 0 ? QString::number(qRound64(track.durationSeconds * 1000)) : QString()}});
}

Route routeForShelf(const QString& key, const ShelfLook& look)
{
    QMap<QString, QString> params{{QStringLiteral("key"), key}};
    if (!look.title.isEmpty()) {
        params.insert(QStringLiteral("title"), look.title);
    }
    if (look.type != catalog::ResourceType::Unknown) {
        params.insert(QStringLiteral("type"), catalog::resourceTypeName(look.type));
    }
    if (!look.tile.isEmpty()) {
        params.insert(QStringLiteral("tile"), look.tile);
    }
    return Route(Route::Kind::Shelf, params);
}

Route routeForCountryShelf(const QString& key, const QString& country, const ShelfLook& look)
{
    Route route = routeForShelf(key, look);
    route.setParam(QStringLiteral("country"), country);
    return route;
}

Route routeForUploads(const QString& query, catalog::ResourceType type)
{
    return Route(Route::Kind::Uploads,
                 {{QStringLiteral("query"), query}, {QStringLiteral("type"), catalog::resourceTypeName(type)}});
}

Route routeForCountry(const QString& country)
{
    return Route(Route::Kind::Country, {{QStringLiteral("code"), country}});
}

Route routeForServedTile(const catalog::CatalogItem& item)
{
    return routeForShelf(core::home::servedTileId(item),
                         {.title = item.title, .type = catalog::ResourceType::Playlist});
}

} // namespace lmp::ui::catalog_routes
