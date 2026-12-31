#include "ui/broadcasts/LiveRadioViewModel.h"

#include "core/addon/AddonSongIdentity.h"
#include "core/broadcast/SongOnAir.h"
#include "core/library/TrackActions.h"
#include "core/model/CatalogSourceKey.h"
#include "core/playback/PlayerController.h"
#include "core/stations/SavedStations.h"
#include "ui/player/PlayerBarViewModel.h"
#include "ui/tracks/TrackMenuController.h"

#include <algorithm>
#include <utility>

namespace lmp::ui {

LiveRadioViewModel::LiveRadioViewModel(PlayerBarViewModel& bar, core::PlayerController& player,
                                       core::TrackActions& actions, TrackMenuController& trackMenu,
                                       std::function<void(const QString& words)> search, QObject* parent)
    : QObject(parent)
    , m_bar(bar)
    , m_player(player)
    , m_actions(actions)
    , m_trackMenu(trackMenu)
    , m_search(std::move(search))
{
    connect(&m_bar, &PlayerBarViewModel::trackChanged, this, &LiveRadioViewModel::gather);
    connect(&m_player, &core::PlayerController::queueChanged, this, &LiveRadioViewModel::gather);
    connect(&m_actions, &core::TrackActions::savedStationsChanged, this, &LiveRadioViewModel::gather);
    connect(&m_player, &core::PlayerController::broadcastTitleChanged, this, &LiveRadioViewModel::songChanged);
    gather();
}

QString LiveRadioViewModel::title() const
{
    return m_showsSaved ? tr("Your stations") : tr("More stations");
}

QString LiveRadioViewModel::song() const
{
    // What another device hears is not known here.
    if (!m_bar.live() || m_bar.remote()) {
        return {};
    }
    return core::broadcast::songOnAir(m_player.broadcastTitle(), m_bar.shownTrack()->title);
}

void LiveRadioViewModel::findSong()
{
    if (const QString words = song(); !words.isEmpty()) {
        m_search(words);
    }
}

void LiveRadioViewModel::play(int row)
{
    if (row >= 0 && row < m_stations.count()) {
        m_actions.play(m_stations.trackAt(row), m_stations.tracks());
    }
}

void LiveRadioViewModel::prepareMenu(int row)
{
    if (row >= 0 && row < m_stations.count()) {
        m_trackMenu.prepare(m_stations.trackAt(row), m_stations.tracks());
    }
}

void LiveRadioViewModel::gather()
{
    if (!m_bar.live()) {
        return;
    }
    const core::Track& onAir = *m_bar.shownTrack();
    QList<core::Track> stations = m_actions.savedStations();
    const bool areSaved = !stations.isEmpty();
    show(areSaved ? stations : startedAmong(), onAir, areSaved);
    emit songChanged();
}

void LiveRadioViewModel::show(const QList<core::Track>& stations, const core::Track& onAir, bool areSaved)
{
    // The same station may have come from another addon than the saved one.
    using core::stations::SavedStations;
    const auto playing = std::ranges::find(stations, SavedStations::keyOf(onAir), &SavedStations::keyOf);
    const QString playingKey = playing == stations.cend() ? QString() : core::catalogSourceKey(*playing);
    m_stations.setTracks(stations);
    m_stations.setPlayingKey(playingKey);

    // Another device reports every few seconds, mostly the same station.
    const RadioColours colours = radioColoursOf(radioLookOf(onAir));
    const bool hasOthers = stations.size() > (playingKey.isEmpty() ? 0 : 1);
    if (areSaved == m_showsSaved && hasOthers == m_hasOthers && colours == m_colours) {
        return;
    }
    m_showsSaved = areSaved;
    m_hasOthers = hasOthers;
    m_colours = colours;
    emit changed();
}

QList<core::Track> LiveRadioViewModel::startedAmong() const
{
    QList<core::Track> stations = m_bar.startedAmong();
    stations.removeIf([](const core::Track& track) { return !core::addon::isStation(track); });
    return stations;
}

} // namespace lmp::ui
