#include "ui/catalog/AlbumLinkOpener.h"

#include "ui/catalog/CatalogPageViewModel.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "ui/tracks/TrackListModel.h"

#include <QLoggingCategory>

#include <algorithm>
#include <utility>

namespace lmp::ui {

namespace {

Q_LOGGING_CATEGORY(lcLinks, "lmp.ui.links")

} // namespace

AlbumLinkOpener::AlbumLinkOpener(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
    connect(&m_deps.page, &CatalogPageViewModel::changed, this, &AlbumLinkOpener::playWhenLoaded);
}

void AlbumLinkOpener::open(const QString& text)
{
    const std::optional<core::links::AlbumLink> link = core::links::readAlbumLink(text);
    if (!link) {
        qCWarning(lcLinks) << "Ignored a link the player does not know";
        return;
    }
    m_loading.reset();
    m_waiting = link;
    followWaiting();
}

void AlbumLinkOpener::followWaiting()
{
    if (!m_waiting) {
        return;
    }
    if (!m_deps.catalogueReady()) {
        if (!m_deps.accountSelected()) {
            m_waiting.reset();
            emit refused(tr("Sign in to the server this album is on to open it here."));
        }
        return;
    }

    const core::links::AlbumLink link = *std::exchange(m_waiting, std::nullopt);
    if (!shows(link)) {
        m_deps.navigator.push(Route(Route::Kind::CatalogDetail, {{QStringLiteral("type"), QStringLiteral("album")},
                                                                 {QStringLiteral("id"), link.albumId}}));
    }
    if (link.play) {
        m_loading = link;
        playWhenLoaded();
    }
}

bool AlbumLinkOpener::shows(const core::links::AlbumLink& link) const
{
    const Route current = m_deps.navigator.current();
    return current.kind() == Route::Kind::CatalogDetail
        && current.param(QStringLiteral("type")) == QLatin1StringView("album")
        && current.param(QStringLiteral("id")) == link.albumId;
}

void AlbumLinkOpener::playWhenLoaded()
{
    if (!m_loading) {
        return;
    }
    if (!shows(*m_loading)) {
        // Another page was opened meanwhile.
        m_loading.reset();
        return;
    }
    if (m_deps.page.loading()) {
        return;
    }

    const core::links::AlbumLink link = *std::exchange(m_loading, std::nullopt);
    const QList<core::Track>& songs = m_deps.page.tracks()->tracks();
    if (songs.isEmpty()) {
        return;
    }
    const auto asked = std::ranges::find(songs, link.trackId, &core::Track::catalogId);
    if (link.trackId.isEmpty() || asked == songs.end()) {
        m_deps.page.play();
        return;
    }
    m_deps.page.playRow(static_cast<int>(std::distance(songs.begin(), asked)));
}

} // namespace lmp::ui
