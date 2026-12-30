#include "ui/catalog/CatalogItemMenu.h"

#include "core/catalog/CatalogParser.h"
#include "core/catalog/CatalogPresentation.h"
#include "core/catalog/CatalogService.h"
#include "core/library/TrackActions.h"
#include "core/share/ShareLinks.h"
#include "ui/catalog/CatalogCardModel.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/navigation/Navigator.h"
#include "ui/share/ShareController.h"
#include "ui/toasts/ToastQueue.h"

namespace lmp::ui {

namespace catalog = core::catalog;

CatalogItemMenu::CatalogItemMenu(Parts parts, QObject* parent)
    : QObject(parent)
    , m_catalog(parts.catalog)
    , m_actions(parts.actions)
    , m_navigator(parts.navigator)
    , m_toasts(parts.toasts)
    , m_share(parts.share)
    , m_canDownload(std::move(parts.canDownload))
    , m_download(std::move(parts.download))
    , m_providerAlbum(std::move(parts.providerAlbum))
{
}

bool CatalogItemMenu::prepare(CatalogCardModel* cards, int row)
{
    const catalog::CatalogItem* item = cards != nullptr ? cards->itemAt(row) : nullptr;
    return item != nullptr && prepareItem(*item);
}

bool CatalogItemMenu::prepareItem(const catalog::CatalogItem& item)
{
    if (item.track || item.type == catalog::ResourceType::Song || item.type == catalog::ResourceType::Unknown) {
        return false;
    }
    if (item.type == catalog::ResourceType::Artist) {
        prepareArtist(item);
        return true;
    }
    prepareList({.title = item.title,
                 .subtitle = catalog::bylineOf(item),
                 .artworkUrl = item.artworkUrl,
                 .source = m_catalog.tags().pageSource(item.catalogId),
                 .load = loaderOf(item)},
                [this, item]() { openItem(item); });
    return true;
}

void CatalogItemMenu::prepareChart(const catalog::ChartDescriptor& chart)
{
    const auto open = [this, ref = chart.ref]() { m_navigator.push(catalog_routes::routeForChart(ref)); };
    if (chart.ref.resourceType != catalog::ResourceType::Song) {
        prepareLink(open);
        return;
    }
    const auto load = [this, ref = chart.ref]() {
        return m_catalog.chart(ref).then([](const core::Result<catalog::Chart>& answer) -> core::Result<QList<core::Track>> {
            if (!answer) {
                return answer.failure();
            }
            QList<core::Track> songs;
            for (const catalog::CatalogItem& item : answer.value().shelf.items) {
                if (item.track) {
                    songs.append(*item.track);
                }
            }
            return songs;
        });
    };
    prepareList({.title = chart.title.isEmpty() ? chart.name : chart.title, .subtitle = chart.subtitle, .load = load}, open);
}

void CatalogItemMenu::prepareLink(std::function<void()> open)
{
    ++m_request;
    m_artist.reset();
    m_list.reset();
    m_open = std::move(open);
    m_menu.setItems({{.id = QStringLiteral("details"), .label = tr("View details"), .iconName = QStringLiteral("info")}});
}

void CatalogItemMenu::prepareArtist(const catalog::CatalogItem& artist)
{
    ++m_request;
    m_list.reset();
    m_artist = artist;
    m_open = [this, artist]() { openItem(artist); };

    // An artist has no song list to queue from here.
    QList<MenuItemListModel::Item> items{
        {.id = QStringLiteral("details"), .label = tr("Go to artist"), .iconName = QStringLiteral("info")}};
    if (m_share != nullptr && m_share->available() && artist.artistTarget) {
        items.append({.id = QStringLiteral("share"), .label = tr("Share"), .iconName = QStringLiteral("share"),
                      .separatorBefore = true});
    }
    m_menu.setItems(std::move(items));
}

void CatalogItemMenu::prepareList(SongList list, std::function<void()> open)
{
    ++m_request;
    m_artist.reset();
    m_list = std::move(list);
    m_open = std::move(open);

    const bool sharing = m_share != nullptr && m_share->available();
    QList<MenuItemListModel::Item> items{
        {.id = QStringLiteral("play"), .label = tr("Play now"), .iconName = QStringLiteral("play")},
        {.id = QStringLiteral("next"), .label = tr("Play next"), .iconName = QStringLiteral("play-next")},
        {.id = QStringLiteral("queue"), .label = tr("Add to queue"), .iconName = QStringLiteral("queue-add")},
        {.id = QStringLiteral("shuffle"), .label = tr("Shuffle"), .iconName = QStringLiteral("shuffle")}};
    // Its songs load only when an item needs them, so Download is always offered.
    if (m_download && m_canDownload && m_canDownload()) {
        items.append({.id = QStringLiteral("download"), .label = tr("Download"), .iconName = QStringLiteral("download"),
                      .separatorBefore = true});
    }
    if (sharing) {
        items.append({.id = QStringLiteral("share"), .label = tr("Share"), .iconName = QStringLiteral("share"),
                      .separatorBefore = true});
    }
    items.append({.id = QStringLiteral("details"), .label = tr("View details"), .iconName = QStringLiteral("info"),
                  .separatorBefore = !sharing});
    m_menu.setItems(std::move(items));
}

void CatalogItemMenu::trigger(const QString& itemId)
{
    if (itemId == QLatin1StringView("details")) {
        if (m_open) {
            m_open();
        }
        return;
    }
    if (m_artist) {
        if (itemId == QLatin1StringView("share")) {
            shareArtist();
        }
        return;
    }
    if (!m_list) {
        return;
    }
    withTracks([this, itemId, list = *m_list](const QList<core::Track>& tracks) { run(itemId, list, tracks); });
}

void CatalogItemMenu::run(const QString& itemId, const SongList& list, const QList<core::Track>& tracks)
{
    if (itemId == QLatin1StringView("play")) {
        m_actions.playList(tracks);
    } else if (itemId == QLatin1StringView("next")) {
        m_actions.playAllNext(tracks);
    } else if (itemId == QLatin1StringView("queue")) {
        m_actions.addAllToQueue(tracks);
    } else if (itemId == QLatin1StringView("shuffle")) {
        m_actions.shufflePlay(tracks);
    } else if (itemId == QLatin1StringView("download") && m_download) {
        (void)m_download(list.title, list.subtitle, list.artworkUrl, tracks);
    } else if (itemId == QLatin1StringView("share") && m_share != nullptr) {
        m_share->share({.kind = core::share::ShareKind::List,
                        .title = list.title,
                        .subtitle = list.subtitle,
                        .artworkUrl = list.artworkUrl,
                        .tracks = tracks},
                       tr("Could not share this playlist."));
    }
}

void CatalogItemMenu::openItem(const catalog::CatalogItem& item)
{
    if (const std::optional<Route> route = catalog_routes::routeForItem(item)) {
        m_navigator.push(*route);
    }
}

void CatalogItemMenu::shareArtist()
{
    if (m_share == nullptr || !m_artist->artistTarget) {
        return;
    }
    core::account::LibraryArtistIdentity identity = m_artist->artistTarget->identity;
    if (identity.name.trimmed().isEmpty()) {
        identity.name = m_artist->title;
    }
    m_share->share({.kind = core::share::ShareKind::Artist, .artworkUrl = m_artist->artworkUrl, .artist = identity},
                   tr("Could not share this artist."));
}

std::function<CatalogItemMenu::SongsLoad()> CatalogItemMenu::loaderOf(const catalog::CatalogItem& item)
{
    const auto songsOf = [](QFuture<core::Result<catalog::Detail>> detail) {
        return detail.then([](const core::Result<catalog::Detail>& answer) -> core::Result<QList<core::Track>> {
            if (!answer) {
                return answer.failure();
            }
            return answer.value().tracks;
        });
    };
    if (item.collectionTarget && m_providerAlbum) {
        return [this, songsOf, identity = *item.collectionTarget, artist = catalog::bylineOf(item)]() {
            return songsOf(m_providerAlbum(identity, artist));
        };
    }
    if (!item.externalPlaylistId.isEmpty()) {
        return [this, songsOf, id = item.externalPlaylistId]() { return songsOf(m_catalog.externalPlaylist(id)); };
    }
    if (!item.catalogId.isEmpty()) {
        return [this, songsOf, type = item.type, id = item.catalogId]() { return songsOf(m_catalog.detail(type, id)); };
    }
    return {};
}

void CatalogItemMenu::withTracks(const std::function<void(const QList<core::Track>&)>& use)
{
    const QString message = tr("That didn't work. Try again.");
    if (!m_list->load) {
        (void)m_toasts.show(message, true);
        return;
    }
    const quint64 request = m_request;
    m_list->load().then(this, [this, request, message, source = m_list->source,
                               use](const core::Result<QList<core::Track>>& songs) {
        if (request != m_request) {
            return;
        }
        if (!songs || songs.value().isEmpty()) {
            (void)m_toasts.show(songs ? message : catalog::pageFailureText(songs.failure(), source, message), true);
            return;
        }
        use(songs.value());
    });
}

} // namespace lmp::ui
