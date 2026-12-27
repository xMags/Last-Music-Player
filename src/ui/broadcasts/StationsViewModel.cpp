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
}

QString StationsViewModel::country() const
{
    return m_pickedCountry.value_or(m_parts.country());
}

QString StationsViewModel::countryName() const
{
    return country().isEmpty() ? tr("Worldwide") : core::catalog::regionDisplayName(country());
}

QString StationsViewModel::heading() const
{
    if (!m_name.isEmpty()) {
        return tr("Stations named \"%1\"").arg(m_name);
    }
    return country().isEmpty() ? tr("Popular worldwide") : tr("Popular in %1").arg(countryName());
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

void StationsViewModel::find(const QString& name)
{
    const QString wanted = name.trimmed();
    if (wanted == m_name) {
        return;
    }
    m_name = wanted;
    m_found.setTracks({});
    askForStations();
}

void StationsViewModel::chooseCountry(const QString& code)
{
    m_pickedCountry = code;
    m_name.clear();
    m_found.setTracks({});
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
        m_found.setTracks({});
    }
    emit changed();
    QFuture<core::catalog::BroadcastSource::Stations> answer =
        m_name.isEmpty() ? source.popularStations(country()) : source.stationsNamed(m_name);
    answer.then(this, [this, request = m_request](const core::catalog::BroadcastSource::Stations& stations) {
        if (request == m_request) {
            showFound(stations);
        }
    });
}

void StationsViewModel::showFound(const core::catalog::BroadcastSource::Stations& answer)
{
    m_isAsking = false;
    if (answer && !answer.value().isEmpty()) {
        m_found.setTracks(m_parts.actions.withLikes(answer.value()));
        followPlayer();
    } else if (answer) {
        m_found.setTracks({});
        m_error = m_name.isEmpty() ? tr("No stations found for this country.") : tr("No stations by this name.");
    } else if (m_found.count() == 0) {
        m_error = tr("Live radio is not available right now.");
    }
    emit changed();
}

void StationsViewModel::followPlayer()
{
    const std::optional<core::Track>& current = m_parts.player.currentTrack();
    const QString key = current ? core::catalogSourceKey(*current) : QString();
    m_recent.setPlayingKey(key);
    m_found.setPlayingKey(key);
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
