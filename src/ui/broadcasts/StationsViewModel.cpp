#include "ui/broadcasts/StationsViewModel.h"

#include "core/catalog/ContentLanguages.h"
#include "core/library/TrackActions.h"
#include "core/model/CatalogSourceKey.h"
#include "core/playback/PlayerController.h"
#include "ui/broadcasts/PlayedBroadcasts.h"
#include "ui/navigation/Navigator.h"
#include "ui/tracks/TrackMenuController.h"

#include <QLocale>
#include <QVariantMap>

#include <algorithm>
#include <utility>

namespace lmp::ui {

namespace {

struct Country {
    QString code;
    QString name;
};

// Every country by name.
[[nodiscard]] QList<Country> allCountries()
{
    QList<Country> countries;
    for (int value = QLocale::AnyTerritory + 1; value <= QLocale::LastTerritory; ++value) {
        const QString code = QLocale::territoryToCode(static_cast<QLocale::Territory>(value));
        const QString name = core::catalog::regionDisplayName(code);
        // Regions of several countries have numbers.
        if (code.size() == 2 && name != code) {
            countries.append({code.toLower(), name});
        }
    }
    std::ranges::sort(countries, [](const Country& left, const Country& right) {
        return left.name.localeAwareCompare(right.name) < 0;
    });
    return countries;
}

} // namespace

StationsViewModel::StationsViewModel(Parts parts, QObject* parent)
    : QObject(parent)
    , m_parts(std::move(parts))
{
    connect(&m_parts.navigator, &Navigator::currentChanged, this, &StationsViewModel::refresh);
    connect(&m_parts.player, &core::PlayerController::currentTrackChanged, this, &StationsViewModel::followPlayer);
    connect(&m_parts.player, &core::PlayerController::stateChanged, this, &StationsViewModel::followState);
    connect(&m_parts.actions, &core::TrackActions::savedStationsChanged, this, &StationsViewModel::followSavedStations);
    gatherStops();
}

QString StationsViewModel::country() const
{
    return m_pickedCountry.value_or(m_parts.country());
}

QString StationsViewModel::countryName() const
{
    return country().isEmpty() ? tr("Worldwide") : core::catalog::regionDisplayName(country());
}

int StationsViewModel::tuned() const
{
    const auto find = [this](const StationStop& wanted) {
        return std::ranges::find_if(m_stops, [&wanted](const StationStop& stop) { return stop.isSameAs(wanted); });
    };
    const auto stop = find(m_tunedStop);
    const auto shown = stop == m_stops.cend() ? find(StationStop{}) : stop;
    return static_cast<int>(shown - m_stops.cbegin());
}

void StationsViewModel::setColumns(int columns)
{
    if (columns == m_columns) {
        return;
    }
    m_columns = columns;
    if (m_name.isEmpty()) {
        showTuned();
    }
    emit columnsChanged();
}

void StationsViewModel::setCountrySearch(const QString& search)
{
    if (search != m_countrySearch) {
        m_countrySearch = search;
        emit countryChoicesChanged();
    }
}

QVariantList StationsViewModel::countryChoices() const
{
    const QString query = m_countrySearch.trimmed();
    const QString current = country();
    QList<Country> countries = allCountries();
    countries.prepend({QString(), tr("Worldwide")});

    QVariantList choices;
    for (const Country& offered : std::as_const(countries)) {
        if (offered.name.contains(query, Qt::CaseInsensitive)) {
            choices.append(QVariantMap{{QStringLiteral("name"), offered.name},
                                       {QStringLiteral("code"), offered.code},
                                       {QStringLiteral("selected"), offered.code == current}});
        }
    }
    return choices;
}

void StationsViewModel::refresh()
{
    if (m_parts.navigator.current().kind() != Route::Kind::Stations) {
        return;
    }
    readRecent();
    // Their addons may have come or gone.
    gatherStops();
    askForStations();
}

void StationsViewModel::followSource()
{
    // An answer on its way is from the old ones.
    ++m_request;
    m_isAsking = false;
    forgetStations();
    emit changed();
    refresh();
}

void StationsViewModel::find(const QString& name)
{
    const QString wanted = name.trimmed();
    if (wanted == m_name) {
        return;
    }
    m_name = wanted;
    if (m_name.isEmpty()) {
        showTuned();
    } else {
        m_found.setTracks({});
    }
    askForStations();
}

bool StationsViewModel::openSaved()
{
    const bool isOpen = m_parts.navigator.current().kind() == Route::Kind::Stations;
    const bool showsThem = m_name.isEmpty() && (!m_stops.constFirst().isSaved || tuned() == 0);
    if (isOpen && showsThem) {
        return false;
    }
    find({});
    if (m_stops.constFirst().isSaved) {
        tune(0);
    }
    if (!isOpen) {
        m_parts.navigator.push(Route(Route::Kind::Stations));
    }
    return true;
}

void StationsViewModel::tune(int stop)
{
    if (stop < 0 || stop >= m_stops.size() || stop == tuned()) {
        return;
    }
    m_tunedStop = {.sound = m_stops.at(stop).sound, .isSaved = m_stops.at(stop).isSaved};
    m_shownLimit = StationsPerStep;
    emit tunedStationsChanged();
    showTuned();
    emit changed();
}

void StationsViewModel::showMore()
{
    if (!m_name.isEmpty() || m_shownLimit >= m_stops.at(tuned()).stations.size()) {
        return;
    }
    m_shownLimit += StationsPerStep;
    showTuned();
}

void StationsViewModel::toggleTuned()
{
    if (tunedHoldsCurrent()) {
        m_parts.player.togglePlay();
        return;
    }
    (void)m_parts.actions.playList(m_found.tracks());
}

void StationsViewModel::chooseCountry(const QString& code)
{
    m_pickedCountry = code;
    m_name.clear();
    m_tunedStop = StationStop{};
    forgetStations();
    emit countryChoicesChanged();
    askForStations();
}

void StationsViewModel::readRecent()
{
    readPlayedStations(m_parts.reader, RecentLimit).then(this, [this](const QList<core::Track>& stations) {
        m_recent.setTracks(m_parts.actions.withLikes(stations));
        followPlayer();
        m_isReady = true;
        emit changed();
    });
}

void StationsViewModel::askForStations()
{
    ++m_request;
    m_isAsking = true;
    m_error.clear();
    emit changed();
    QFuture<core::catalog::BroadcastSource::Stations> answer =
        m_name.isEmpty() ? m_parts.broadcasts.popularStations(country()) : m_parts.broadcasts.stationsNamed(m_name);
    answer.then(this, [this, request = m_request](const core::catalog::BroadcastSource::Stations& stations) {
        if (request == m_request) {
            showAnswer(stations);
        }
    });
}

void StationsViewModel::showAnswer(const core::catalog::BroadcastSource::Stations& answer)
{
    m_isAsking = false;
    if (answer && !answer.value().isEmpty()) {
        if (m_name.isEmpty()) {
            showCountry(stationStops(answer.value()));
        } else {
            m_found.setTracks(m_parts.actions.withLikes(answer.value()));
        }
        followPlayer();
    } else if (answer && m_name.isEmpty()) {
        forgetStations();
        m_error = tr("No stations found for this country.");
    } else if (answer) {
        m_found.setTracks({});
        m_error = tr("No stations by this name.");
    } else {
        m_error = tr("Live radio is not available right now.");
    }
    emit changed();
}

void StationsViewModel::showCountry(const QList<StationStop>& stops)
{
    m_countryStops = stops;
    gatherStops();
}

void StationsViewModel::gatherStops()
{
    m_stops = m_countryStops;
    if (const QList<core::Track> saved = m_parts.actions.savedStations(); !saved.isEmpty()) {
        m_stops.prepend({.stations = saved, .isSaved = true});
    }
    const StationStop& stop = m_stops.at(tuned());
    m_tunedStop = {.sound = stop.sound, .isSaved = stop.isSaved};
    m_stopModel.setStops(m_stops);
    if (m_name.isEmpty()) {
        showTuned();
    }
}

void StationsViewModel::showTuned()
{
    const StationStop& stop = m_stops.at(tuned());
    // The saved ones all show, in their own order.
    const QList<core::Track> stations =
        stop.isSaved ? stop.stations : fullRowsOf(withLooksApart(stop.stations, m_shownLimit), m_columns);
    m_found.setTracks(m_parts.actions.withLikes(stations));
    followState();
}

void StationsViewModel::forgetStations()
{
    if (!m_name.isEmpty()) {
        m_found.setTracks({});
    }
    m_shownLimit = StationsPerStep;
    showCountry({StationStop{}});
}

void StationsViewModel::followSavedStations()
{
    m_recent.setTracks(m_parts.actions.withLikes(m_recent.tracks()));
    if (!m_name.isEmpty()) {
        m_found.setTracks(m_parts.actions.withLikes(m_found.tracks()));
    }
    gatherStops();
    emit changed();
}

void StationsViewModel::followPlayer()
{
    const std::optional<core::Track>& current = m_parts.player.currentTrack();
    const QString key = current ? core::catalogSourceKey(*current) : QString();
    m_recent.setPlayingKey(key);
    m_found.setPlayingKey(key);
    followState();
}

void StationsViewModel::followState()
{
    const bool isOnAir = m_parts.player.playingOrStarting() && tunedHoldsCurrent();
    if (std::exchange(m_isOnAir, isOnAir) != isOnAir) {
        emit changed();
    }
}

bool StationsViewModel::tunedHoldsCurrent() const
{
    const std::optional<core::Track>& current = m_parts.player.currentTrack();
    if (!current) {
        return false;
    }
    const QString key = core::catalogSourceKey(*current);
    return std::ranges::any_of(m_stops.at(tuned()).stations,
                               [&key](const core::Track& station) { return core::catalogSourceKey(station) == key; });
}

void StationsViewModel::play(TrackListModel* stations, int row)
{
    if (stations != nullptr && row >= 0 && row < stations->count()) {
        m_parts.actions.play(stations->trackAt(row), stations->tracks());
    }
}

void StationsViewModel::toggleSaved(int row)
{
    if (row >= 0 && row < m_found.count()) {
        (void)m_parts.actions.toggleLike(m_found.trackAt(row));
    }
}

void StationsViewModel::prepareMenu(TrackListModel* stations, int row)
{
    if (stations != nullptr && row >= 0 && row < stations->count()) {
        m_parts.trackMenu.prepare(stations->trackAt(row), stations->tracks());
    }
}

} // namespace lmp::ui
