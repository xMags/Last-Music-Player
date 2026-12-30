#include "ui/catalog/MoreLikeThis.h"

#include "core/addon/AddonPages.h"
#include "core/catalog/CatalogService.h"
#include "core/melometa/MelometaItems.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace lmp::ui {

namespace catalog = core::catalog;
namespace routes = catalog_routes;

MoreLikeThis::MoreLikeThis(Parts parts, QObject* parent)
    : QObject(parent)
    , m_parts(std::move(parts))
{
}

void MoreLikeThis::clear()
{
    ++m_request;
    m_albums.setItems({});
}

void MoreLikeThis::showBeside(const Album& album)
{
    clear();
    if (!m_parts.usesCatalogue() || !isFromCatalogue(album.songs)) {
        return;
    }
    m_parts.catalog.relatedAlbums(album.identity, album.artist)
        .then(this, [this, request = m_request](const core::Result<QList<catalog::CatalogItem>>& found) {
            if (request != m_request || !found) {
                return;
            }
            const QList<catalog::CatalogItem>& albums = found.value();
            m_albums.setItems(albums.first(std::min(albums.size(), AlbumLimit)));
        });
}

bool MoreLikeThis::isFromCatalogue(const QList<core::Track>& songs) const
{
    return std::any_of(songs.cbegin(), songs.cend(), [this](const core::Track& song) {
        const core::account::LibraryArtistIdentity artist = routes::artistIdentityOf(song, m_parts.catalog.tags());
        return !song.sourceUrl.isEmpty() && !core::melometa::isMelometa(artist)
            && !core::addon::AddonPages::isAddons(artist);
    });
}

void MoreLikeThis::openAlbum(int row)
{
    const catalog::CatalogItem* album = m_albums.itemAt(row);
    if (album == nullptr) {
        return;
    }
    if (const std::optional<Route> route = routes::routeForItem(*album)) {
        m_parts.navigator.push(*route);
    }
}

} // namespace lmp::ui
