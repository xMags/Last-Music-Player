#include "ui/catalog/MoreByArtist.h"

#include "core/addon/AddonPages.h"
#include "core/catalog/CatalogService.h"
#include "core/melometa/MelometaPages.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace lmp::ui {

namespace catalog = core::catalog;
namespace routes = catalog_routes;

namespace {

// Whether `byline` names `artist` first: "Mara Quill & Friends" does for "Mara Quill", but
// "Marathon" doesn't for "Mara".
[[nodiscard]] bool leadsWith(const QString& byline, const QString& artist)
{
    if (artist.isEmpty() || !byline.startsWith(artist, Qt::CaseInsensitive)) {
        return false;
    }
    return byline.size() == artist.size() || !byline.at(artist.size()).isLetterOrNumber();
}

[[nodiscard]] bool isSameTitle(const QString& left, const QString& right)
{
    return left.trimmed().compare(right.trimmed(), Qt::CaseInsensitive) == 0;
}

// The section to show: the albums, or the singles of an artist without other albums.
[[nodiscard]] std::optional<catalog::Shelf> othersIn(const catalog::Detail& artist, const QString& besideTitle)
{
    for (const catalog::ArtistSection wanted : std::array{catalog::ArtistSection::Albums,
                                                          catalog::ArtistSection::Singles}) {
        for (catalog::Shelf section : artist.sections) {
            if (section.id != catalog::artistSectionId(wanted)) {
                continue;
            }
            section.items.removeIf([&besideTitle](const catalog::CatalogItem& release) {
                return isSameTitle(release.title, besideTitle);
            });
            if (!section.items.isEmpty()) {
                return section;
            }
        }
    }
    return std::nullopt;
}

} // namespace

MoreByArtist::MoreByArtist(Parts parts, QObject* parent)
    : QObject(parent)
    , m_parts(std::move(parts))
    , m_loader(m_parts.catalog)
{
}

QString MoreByArtist::title() const
{
    return m_artistName.isEmpty() ? QString() : tr("More by %1").arg(m_artistName);
}

void MoreByArtist::clear()
{
    ++m_request;
    m_artistName.clear();
    m_artist = {};
    m_sectionId.clear();
    m_sectionTitle.clear();
    m_albums.setItems({});
    emit changed();
}

void MoreByArtist::showBeside(const Album& album)
{
    clear();
    if (!m_parts.opensArtists()) {
        return;
    }
    const auto byAlbumArtist = [this, &album](const core::Track& song) {
        const QString name = routes::artistIdentityOf(song, m_parts.catalog.tags()).name;
        return !song.sourceUrl.isEmpty() && leadsWith(album.artist.trimmed(), name);
    };
    const auto song = std::find_if(album.songs.cbegin(), album.songs.cend(), byAlbumArtist);
    if (song == album.songs.cend()) {
        return;
    }

    const catalog::ArtistPageTarget target{.identity = routes::artistIdentityOf(*song, m_parts.catalog.tags()),
                                           .catalogArtistId = {}};
    artistPage(target).then(this, [this, request = m_request, name = target.identity.name,
                                   besideTitle = album.title](const Found& found) {
        if (request != m_request || !found) {
            return;
        }
        m_artistName = name;
        show(found.value(), besideTitle);
    });
}

QFuture<MoreByArtist::Found> MoreByArtist::artistPage(const catalog::ArtistPageTarget& target)
{
    if (m_parts.melometa != nullptr && core::melometa::isMelometa(target.identity)) {
        const catalog::ArtistSection albums = catalog::ArtistSection::Albums;
        return m_parts.melometa->artistSection(target.identity, albums, tr("Albums"))
            .then([target, albums](const core::Result<catalog::Shelf>& shelf) -> Found {
                if (!shelf) {
                    return shelf.failure();
                }
                catalog::Detail detail;
                detail.sections.append(shelf.value());
                detail.sections.last().id = catalog::artistSectionId(albums);
                return catalog::ArtistPageResult{detail, target};
            });
    }
    if (m_parts.addonPages != nullptr && core::addon::AddonPages::isAddons(target.identity)) {
        return m_parts.addonPages->artist(target.identity)
            .then([target](const core::Result<catalog::Detail>& page) -> Found {
                return page ? Found(catalog::ArtistPageResult{page.value(), target}) : Found(page.failure());
            });
    }
    if (!m_parts.usesCatalogue()) {
        return QtFuture::makeReadyValueFuture(Found(
            core::Failure::of(core::FailureKind::NotAvailable, QStringLiteral("Nothing here knows this artist."))));
    }
    return m_loader.load(target);
}

void MoreByArtist::show(const catalog::ArtistPageResult& artist, const QString& besideTitle)
{
    const std::optional<catalog::Shelf> others = othersIn(artist.detail, besideTitle);
    if (!others) {
        return;
    }
    m_artist = artist.effectiveTarget;
    m_sectionId = others->id;
    m_sectionTitle = others->title;
    m_albums.setItems(others->items.first(std::min(others->items.size(), AlbumLimit)));
    emit changed();
}

void MoreByArtist::openAlbum(int row)
{
    const catalog::CatalogItem* album = m_albums.itemAt(row);
    if (album == nullptr) {
        return;
    }
    if (const std::optional<Route> route = routes::routeForItem(*album)) {
        m_parts.navigator.push(*route);
    }
}

void MoreByArtist::openAll()
{
    if (!m_sectionId.isEmpty()) {
        m_parts.navigator.push(routes::routeForArtistSection(m_artist, {.section = m_sectionId,
                                                                        .title = m_sectionTitle,
                                                                        .artistName = m_artistName}));
    }
}

} // namespace lmp::ui
