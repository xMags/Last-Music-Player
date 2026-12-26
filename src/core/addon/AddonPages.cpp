#include "core/addon/AddonPages.h"

#include "core/addon/AddonAsk.h"
#include "core/addon/AddonItemIdentity.h"
#include "core/addon/AddonItems.h"
#include "core/addon/AddonList.h"
#include "core/catalog/CatalogParser.h"

#include <optional>
#include <utility>

namespace lmp::core::addon {

namespace {

[[nodiscard]] AddonPages::Page notFound()
{
    return Failure::of(FailureKind::NotFound, QStringLiteral("no addon has the page"));
}

[[nodiscard]] const QList<catalog::CatalogItem>& foundOf(AddonItemKind kind, const catalog::SearchAll& found)
{
    return kind == AddonItemKind::Artist ? found.artists : found.albums;
}

} // namespace

AddonPages::AddonPages(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
}

bool AddonPages::isAddons(const account::LibraryArtistIdentity& identity)
{
    return addonItemIdentity(identity).has_value();
}

QFuture<AddonPages::Page> AddonPages::artist(const account::LibraryArtistIdentity& identity)
{
    return open(identity)
        .then(this,
              [this, name = identity.name](const Page& page) {
                  if (page || name.trimmed().isEmpty()) {
                      return QtFuture::makeReadyValueFuture(page);
                  }
                  return artistNamed(name);
              })
        .unwrap();
}

QFuture<AddonPages::Page> AddonPages::artistNamed(const QString& name)
{
    return openByName(AddonItemKind::Artist, name,
                      [name](const catalog::CatalogItem& artist) { return isSameName(artist.title, name); });
}

QFuture<Result<catalog::Shelf>> AddonPages::artistSection(const account::LibraryArtistIdentity& identity,
                                                          catalog::ArtistSection section, const QString& title)
{
    return artist(identity).then([section, title](const Page& page) -> Result<catalog::Shelf> {
        if (!page) {
            return page.failure();
        }
        for (catalog::Shelf shelf : page.value().sections) {
            if (shelf.id == catalog::artistSectionId(section)) {
                shelf.title = title;
                return shelf;
            }
        }
        return Failure::of(FailureKind::NotFound, QStringLiteral("the artist has no such section"));
    });
}

QFuture<AddonPages::Page> AddonPages::list(const account::LibraryArtistIdentity& identity, const QString& artist)
{
    const std::optional<AddonItemIdentity> item = addonItemIdentity(identity);
    const bool isAlbum = item && item->kind == AddonItemKind::Album;
    return open(identity)
        .then(this,
              [this, isAlbum, title = identity.name, artist](const Page& page) {
                  if (page || !isAlbum || title.trimmed().isEmpty()) {
                      return QtFuture::makeReadyValueFuture(page);
                  }
                  const auto isWanted = [title, artist](const catalog::CatalogItem& album) {
                      const bool isTheirs = artist.isEmpty()
                          || catalog::bylineOf(album).contains(artist.section(QStringLiteral(", "), 0, 0),
                                                               Qt::CaseInsensitive);
                      return isSameName(album.title, title) && isTheirs;
                  };
                  return openByName(AddonItemKind::Album, QStringLiteral("%1 %2").arg(title, artist).trimmed(),
                                    isWanted);
              })
        .unwrap();
}

QFuture<AddonPages::Page> AddonPages::open(const account::LibraryArtistIdentity& identity)
{
    const std::optional<AddonItemIdentity> item = addonItemIdentity(identity);
    if (!item || item->itemId.isEmpty()) {
        return QtFuture::makeReadyValueFuture(notFound());
    }
    const AddonAbility needed =
        item->kind == AddonItemKind::Podcast ? AddonAbility::Podcasts : AddonAbility::Pages;
    for (const AddonConnection& addon : m_deps.addons.connections(needed)) {
        if (addon.addonId == item->addonId) {
            return m_deps.client.page(addon, item->kind, item->itemId, m_deps.country());
        }
    }
    return QtFuture::makeReadyValueFuture(notFound());
}

QFuture<AddonPages::Page> AddonPages::openByName(AddonItemKind kind, const QString& query, const IsWanted& isWanted)
{
    const QList<AddonConnection> addons = m_deps.addons.connections(AddonAbility::Search | AddonAbility::Pages);
    const auto ask = [this, kind, query, isWanted](const AddonConnection& addon) {
        return m_deps.client.search(addon, query, m_deps.country())
            .then(this,
                  [this, kind, isWanted, addon](const Result<AddonFindings>& answer) {
                      if (!answer) {
                          return QtFuture::makeReadyValueFuture(Page(answer.failure()));
                      }
                      for (const catalog::CatalogItem& item : foundOf(kind, answer.value().found)) {
                          if (isWanted(item)) {
                              return m_deps.client.page(addon, kind, item.catalogId, m_deps.country());
                          }
                      }
                      return QtFuture::makeReadyValueFuture(notFound());
                  })
            .unwrap();
    };
    return askInOrder<catalog::Detail>(this, addons, ask, [](const catalog::Detail&) { return true; });
}

} // namespace lmp::core::addon
