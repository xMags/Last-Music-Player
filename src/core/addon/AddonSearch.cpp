#include "core/addon/AddonSearch.h"

#include "core/addon/AddonAsk.h"
#include "core/addon/AddonList.h"

#include <utility>

namespace lmp::core::addon {

namespace {

using catalog::OnlineResults;
using catalog::Progress;

[[nodiscard]] bool hasSomething(const OnlineResults& results)
{
    const catalog::SearchAll& found = results.found;
    return !found.songs.isEmpty() || !found.artists.isEmpty() || !found.albums.isEmpty();
}

} // namespace

AddonSearch::AddonSearch(Dependencies dependencies, std::chrono::milliseconds slowAfter, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
    m_slow.setSingleShot(true);
    m_slow.setInterval(slowAfter);
    connect(&m_slow, &QTimer::timeout, this, &AddonSearch::startFallback);
}

void AddonSearch::start(const QString& query, OnResults onResults)
{
    cancel();
    m_query = query;
    m_onResults = std::move(onResults);
    m_results = {};
    m_shown = Source::None;
    m_fallback.reset();
    m_addonsAsked = !m_deps.addons.connections(AddonAbility::Search).isEmpty();
    askForStations();
    if (!m_addonsAsked) {
        startFallback();
        return;
    }
    // The library's own songs show while the addons are asked.
    const quint64 search = m_search;
    report();
    if (search == m_search) {
        m_slow.start();
        askAddons();
    }
}

void AddonSearch::cancel()
{
    ++m_search;
    m_slow.stop();
    m_onResults = {};
    m_deps.fallback.cancel();
}

void AddonSearch::retryAlbums()
{
    // An addon's answer comes whole, so only the fallback can lack albums.
    if (m_shown != Source::Addon) {
        m_deps.fallback.retryAlbums();
    }
}

void AddonSearch::askAddons()
{
    const auto ask = [this, query = m_query, country = m_deps.country()](const AddonConnection& addon) {
        return m_deps.client.search(addon, query, country);
    };
    const auto isUseful = [](const AddonFindings& findings) { return !findings.isEmpty(); };
    askInOrder<AddonFindings>(this, m_deps.addons.connections(AddonAbility::Search), ask, isUseful)
        .then(this, [this, search = m_search](const Result<AddonFindings>& answer) {
            if (search == m_search) {
                takeFindings(answer);
            }
        });
}

void AddonSearch::askForStations()
{
    const auto ask = [this, query = m_query](const AddonConnection& addon) {
        return m_deps.client.stations(addon, query, {});
    };
    const auto isUseful = [](const QList<Track>& stations) { return !stations.isEmpty(); };
    askInOrder<QList<Track>>(this, m_deps.addons.connections(AddonAbility::Stations), ask, isUseful)
        .then(this, [this, search = m_search](const Result<QList<Track>>& stations) {
            if (search == m_search && stations && !stations.value().isEmpty()) {
                m_results.found.stations = stations.value();
                report();
            }
        });
}

void AddonSearch::takeFindings(const Result<AddonFindings>& answer)
{
    m_slow.stop();
    m_addonsAsked = false;
    if (m_shown == Source::Fallback) {
        return;
    }
    if (!answer || answer.value().isEmpty()) {
        if (m_fallback) {
            takeFallback(*m_fallback);
        } else {
            startFallback();
        }
        return;
    }
    m_deps.fallback.cancel();
    m_shown = Source::Addon;
    OnlineResults results;
    results.found = answer.value().found;
    results.songs = results.artists = results.albums = Progress::Done;
    takeResults(std::move(results));
}

void AddonSearch::startFallback()
{
    if (m_deps.fallbackOn()) {
        m_deps.fallback.start(m_query, [this](const OnlineResults& results) { takeFallback(results); });
        return;
    }
    OnlineResults nothing;
    nothing.songs = nothing.artists = nothing.albums = Progress::Done;
    takeFallback(nothing);
}

void AddonSearch::takeFallback(const OnlineResults& results)
{
    m_fallback = results;
    // Nothing found yet says little while an addon may still answer.
    if (m_addonsAsked && !hasSomething(results)) {
        return;
    }
    if (hasSomething(results)) {
        m_shown = Source::Fallback;
    }
    takeResults(results);
}

void AddonSearch::takeResults(OnlineResults results)
{
    // Stations are asked for by themselves, and may be here already.
    results.found.stations = std::exchange(m_results.found.stations, {});
    m_results = std::move(results);
    report();
}

void AddonSearch::report()
{
    // A copy: the callback may start the next search.
    const OnResults onResults = m_onResults;
    if (onResults) {
        onResults(m_results);
    }
}

} // namespace lmp::core::addon
