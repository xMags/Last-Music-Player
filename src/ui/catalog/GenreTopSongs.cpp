#include "ui/catalog/GenreTopSongs.h"

#include "core/catalog/CatalogService.h"
#include "core/catalog/GenreChart.h"
#include "core/library/TrackActions.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/navigation/Navigator.h"
#include "ui/tracks/TrackMenuController.h"

#include <utility>

namespace lmp::ui {

namespace catalog = core::catalog;

GenreTopSongs::GenreTopSongs(Parts parts, QObject* parent)
    : QObject(parent)
    , m_parts(std::move(parts))
    , m_topSongs(this)
{
    connect(&m_parts.actions, &core::TrackActions::likedChanged, this, [this](const QString& sourceKey, bool liked) {
        m_topSongs.setLiked(sourceKey, liked);
    });
}

void GenreTopSongs::clear()
{
    ++m_request;
    m_chart.reset();
    m_songs.clear();
    m_topSongs.setTracks({});
    stopWaiting();
}

void GenreTopSongs::showFor(const QString& genre)
{
    clear();
    m_pending = true;
    emit changed();

    m_parts.catalog.discovery().then(
        this, [this, genre, request = m_request](const core::Result<catalog::Discovery>& found) {
            if (request != m_request) {
                return;
            }
            const std::optional<catalog::ChartDescriptor> chart =
                found ? catalog::genreChartFor(found.value().charts, genre) : std::nullopt;
            if (!chart) {
                stopWaiting();
                return;
            }
            loadChart(chart->ref);
        });
}

void GenreTopSongs::loadChart(const catalog::ChartRef& chart)
{
    m_chart = chart;
    m_parts.catalog.chart(chart).then(this, [this, request = m_request](const core::Result<catalog::Chart>& loaded) {
        if (request != m_request) {
            return;
        }
        if (loaded) {
            show(loaded.value());
        }
        stopWaiting();
    });
}

void GenreTopSongs::show(const catalog::Chart& chart)
{
    for (const catalog::CatalogItem& item : chart.shelf.items) {
        if (item.track) {
            m_songs.append(*item.track);
        }
    }
    m_songs = m_parts.actions.withLikes(std::move(m_songs));
    m_topSongs.setTracks(m_songs.mid(0, SongsShown));
}

void GenreTopSongs::stopWaiting()
{
    if (!m_pending) {
        return;
    }
    m_pending = false;
    emit changed();
}

void GenreTopSongs::playSong(int row)
{
    if (row >= 0 && row < m_topSongs.count()) {
        m_parts.actions.play(m_topSongs.trackAt(row), m_songs);
    }
}

void GenreTopSongs::likeSong(int row)
{
    if (row >= 0 && row < m_topSongs.count()) {
        [[maybe_unused]] const std::optional<bool> liked = m_parts.actions.toggleLike(m_topSongs.trackAt(row));
    }
}

void GenreTopSongs::prepareSongMenu(int row)
{
    if (row >= 0 && row < m_topSongs.count()) {
        m_parts.trackMenu.prepare(m_topSongs.trackAt(row), m_songs);
    }
}

void GenreTopSongs::openAll()
{
    if (m_chart) {
        m_parts.navigator.push(catalog_routes::routeForChart(*m_chart));
    }
}

} // namespace lmp::ui
