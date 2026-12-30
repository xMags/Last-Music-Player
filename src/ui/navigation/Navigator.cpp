#include "ui/navigation/Navigator.h"

#include <QtGlobal>

namespace lmp::ui {

Navigator::Navigator(QObject* parent)
    : QObject(parent)
{
    m_entries.append(Entry{Route(Route::Kind::Home), 0, {}});
}

// Page view models are children of the navigator and go with it.
Navigator::~Navigator() = default;

Route Navigator::current() const
{
    return m_entries.constLast().route;
}

QList<Route> Navigator::routes() const
{
    QList<Route> routes;
    routes.reserve(m_entries.size());
    for (const Entry& entry : m_entries) {
        routes.append(entry.route);
    }
    return routes;
}

QString Navigator::currentTitle() const
{
    const QString title = current().param(QStringLiteral("title"));
    return title.isEmpty() ? titleFor(current().kind()) : title;
}

qreal Navigator::currentScrollOffset() const
{
    return m_entries.constLast().scrollOffset;
}

QObject* Navigator::currentPage() const
{
    return m_entries.constLast().page.data();
}

void Navigator::push(const Route& route)
{
    emit leaving();
    m_entries.append(Entry{route, 0, {}});
    m_returning = false;
    emit currentChanged();
    emit currentPageChanged();    emit historyChanged();
}

void Navigator::replace(const Route& route)
{
    emit leaving();
    Entry& entry = m_entries.last();
    releasePage(entry);
    entry = Entry{route, 0, {}};
    m_returning = false;
    emit currentChanged();
    emit currentPageChanged();
}

void Navigator::back()
{
    if (!canGoBack()) {
        return;
    }
    emit leaving();
    releasePage(m_entries.last());
    m_entries.removeLast();
    m_returning = true;
    m_returnOffset = m_entries.constLast().scrollOffset;
    emit currentChanged();
    emit currentPageChanged();    emit historyChanged();
}

void Navigator::openView(int kind)
{
    const auto routeKind = static_cast<Route::Kind>(kind);
    const Route route(routeKind);
    if (!route.isMainView()) {
        return;
    }
    push(route);
}

void Navigator::openSettings(const QString& topic)
{
    const Route wanted = topic.isEmpty() ? Route(Route::Kind::Settings)
                                         : Route(Route::Kind::Settings, {{QStringLiteral("topic"), topic}});
    if (current() == wanted) {
        return;
    }
    const bool cameFromTheList = topic.isEmpty() && canGoBack() && m_entries.at(m_entries.size() - 2).route == wanted;
    if (cameFromTheList) {
        back();
    } else {
        push(wanted);
    }
}

void Navigator::startOver()
{
    const bool keepCurrent = current().isMainView();
    if (keepCurrent && m_entries.size() == 1) {
        return;
    }
    if (!keepCurrent) {
        // Nothing returns to the entries let go here, but every change of
        // page tells the page it is left, while its entry still exists.
        emit leaving();
    }
    const qsizetype kept = keepCurrent ? m_entries.size() - 1 : m_entries.size();
    for (qsizetype index = 0; index < kept; ++index) {
        releasePage(m_entries[index]);
    }
    m_entries.remove(0, kept);
    if (keepCurrent) {
        // The page on screen is unchanged: it is not shown again.
        emit historyChanged();
        return;
    }
    m_entries.append(Entry{Route(Route::Kind::Home), 0, {}});
    m_returning = false;
    emit currentChanged();
    emit currentPageChanged();
    emit historyChanged();
}

QString Navigator::currentFocusName() const
{
    return m_entries.isEmpty() ? QString() : m_entries.constLast().focusName;
}

int Navigator::currentFocusIndex() const
{
    return m_entries.isEmpty() ? 0 : m_entries.constLast().focusIndex;
}

void Navigator::setCurrentFocus(const QString& name, int index)
{
    if (m_entries.isEmpty()) {
        return;
    }
    m_entries.last().focusName = name;
    m_entries.last().focusIndex = qMax(0, index);
}

void Navigator::setCurrentScrollOffset(qreal offset)
{
    if (m_entries.isEmpty()) {
        return;
    }
    m_entries.last().scrollOffset = qMax<qreal>(0, offset);
}

void Navigator::setCurrentPage(QObject* page)
{
    Entry& entry = m_entries.last();
    if (entry.page == page) {
        return;
    }
    releasePage(entry);
    if (page != nullptr) {
        page->setParent(this);
    }
    entry.page = page;
    emit currentPageChanged();
}

QString Navigator::titleFor(Route::Kind kind)
{
    switch (kind) {
    case Route::Kind::Home:
        return tr("Home");
    case Route::Kind::Browse:
        return tr("Browse");
    case Route::Kind::Library:
        return tr("Library");
    case Route::Kind::Settings:
        return tr("Settings");
    case Route::Kind::Offline:
        return tr("Downloads");
    case Route::Kind::Podcasts:
        return tr("Podcasts");
    case Route::Kind::NewEpisodes:
        return tr("New episodes");
    case Route::Kind::FollowedPodcasts:
        return tr("Your shows");
    case Route::Kind::PodcastTopics:
    case Route::Kind::PodcastTopic:
        return tr("Topics");
    case Route::Kind::Podcast:
        return tr("Podcast");
    case Route::Kind::Stations:
        return tr("Live radio");
    case Route::Kind::CatalogDetail:
    case Route::Kind::SourceAlbum:
        return tr("Album");
    case Route::Kind::LibraryArtist:
    case Route::Kind::SourceArtist:
        return tr("Artist");
    case Route::Kind::ExternalPlaylist:
        return tr("Playlist");
    case Route::Kind::Shared:
        return tr("Shared");
    case Route::Kind::ArtistSection:
        return tr("Artist");
    case Route::Kind::Uploads:
        return tr("Remixes and uploads");
    case Route::Kind::Shelf:
        return tr("Collection");
    case Route::Kind::Charts:
    case Route::Kind::Chart:
        return tr("Charts");
    case Route::Kind::AroundTheWorld:
    case Route::Kind::Country:
        return tr("Around the world");
    case Route::Kind::Moods:
        return tr("Moods");
    case Route::Kind::Genres:
        return tr("Genres");
    case Route::Kind::Decades:
        return tr("Decades");
    case Route::Kind::Collection:
        return tr("Collection");
    }
    return {};
}

void Navigator::setCurrentParam(const QString& name, const QString& value)
{
    if (current().param(name) == value) {
        return;
    }
    m_entries.last().route.setParam(name, value);
    emit currentParamChanged();
}

void Navigator::releasePage(Entry& entry)
{
    if (entry.page) {
        entry.page->deleteLater();
    }
    entry.page = nullptr;
}

} // namespace lmp::ui
