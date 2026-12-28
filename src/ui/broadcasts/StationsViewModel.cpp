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
    m_stopModel.setStops(m_stops);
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
    const auto stop = std::ranges::find(m_stops, m_tunedSound, &StationStop::sound);
    return stop == m_stops.cend() ? 0 : static_cast<int>(stop - m_stops.cbegin());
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

void StationsViewModel::tune(int stop)
{
    if (stop < 0 || stop >= m_stops.size() || stop == tuned()) {
        return;
    }
    m_tunedSound = m_stops.at(stop).sound;
    emit tunedStationsChanged();
    showTuned();
    emit changed();
}

void StationsViewModel::toggleTuned()
{
    if (tunedHoldsCurrent()) {
        m_parts.player.togglePlay();
        return;
    }
    play(&m_found, 0);
}

void StationsViewModel::chooseCountry(const QString& code)
{
    m_pickedCountry = code;
    m_name.clear();
    m_tunedSound = core::stations::Sound::Unknown;
    forgetStations();
    emit countryChoicesChanged();
    askForStations();
}

void StationsViewModel::readRecent()
{
    readPlayedStations(m_parts.reader, RecentLimit).then(this, [this](const QList<core::Track>& stations) {
        m_recent.setTracks(stations);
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
    core::catalog::BroadcastSource& source = m_parts.broadcasts();
    if (std::exchange(m_source, &source) != &source) {
        forgetStations();
    }
    emit changed();
    QFuture<core::catalog::BroadcastSource::Stations> answer =
        m_name.isEmpty() ? source.popularStations(country()) : source.stationsNamed(m_name);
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
        const QList<core::Track> stations = m_parts.actions.withLikes(answer.value());
        if (m_name.isEmpty()) {
            showCountry(stations);
        } else {
            m_found.setTracks(stations);
        }
        followPlayer();
    } else if (answer && m_name.isEmpty()) {
        forgetStations();
        m_error = tr("No stations found for this country.");
    } else if (answer) {
        m_found.setTracks({});
        m_error = tr("No stations by this name.");
    } else if (m_found.count() == 0) {
        m_error = tr("Live radio is not available right now.");
    }
    emit changed();
}

void StationsViewModel::showCountry(const QList<core::Track>& stations)
{
    m_stops = stationStops(stations);
    if (tuned() == 0) {
        m_tunedSound = core::stations::Sound::Unknown;
    }
    m_stopModel.setStops(m_stops);
    showTuned();
}

void StationsViewModel::showTuned()
{
    m_found.setTracks(fullRowsOf(withLooksApart(m_stops.at(tuned()).stations), m_columns));
    followState();
}

void StationsViewModel::forgetStations()
{
    m_stops = {StationStop{}};
    m_stopModel.setStops(m_stops);
    m_found.setTracks({});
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

void StationsViewModel::prepareMenu(TrackListModel* stations, int row)
{
    if (stations != nullptr && row >= 0 && row < stations->count()) {
        m_parts.trackMenu.prepare(stations->trackAt(row), stations->tracks());
    }
}

} // namespace lmp::ui
