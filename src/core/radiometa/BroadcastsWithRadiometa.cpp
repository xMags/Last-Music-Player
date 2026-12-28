#include "core/radiometa/BroadcastsWithRadiometa.h"

#include "core/mode/ModeService.h"
#include "core/radiometa/StationList.h"

#include <utility>

namespace lmp::core::radiometa {

BroadcastsWithRadiometa::BroadcastsWithRadiometa(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
}

QFuture<BroadcastsWithRadiometa::PopularPodcasts>
BroadcastsWithRadiometa::popularPodcasts(const QString& country, const QString& topic)
{
    return m_deps.sourceInUse().popularPodcasts(country, topic);
}

QFuture<BroadcastsWithRadiometa::Podcasts> BroadcastsWithRadiometa::podcastsNamed(const QString& name)
{
    return m_deps.sourceInUse().podcastsNamed(name);
}

QFuture<BroadcastsWithRadiometa::Stations> BroadcastsWithRadiometa::popularStations(const QString& country)
{
    if (!m_deps.mode.otherStationsOffered()) {
        return askRadiometa({}, country);
    }
    return orRadiometas(m_deps.sourceInUse().popularStations(country), {}, country);
}

QFuture<BroadcastsWithRadiometa::Stations> BroadcastsWithRadiometa::stationsNamed(const QString& name)
{
    if (!m_deps.mode.otherStationsOffered()) {
        return askRadiometa(name, {});
    }
    return orRadiometas(m_deps.sourceInUse().stationsNamed(name), name, {});
}

QFuture<BroadcastsWithRadiometa::Stations>
BroadcastsWithRadiometa::orRadiometas(QFuture<Stations> asked, const QString& name, const QString& country)
{
    return asked
        .then(this,
              [this, name, country](const Stations& answer) {
                  const bool hasSome = answer && !answer.value().isEmpty();
                  return hasSome || !m_deps.mode.radiometaInUse() ? QtFuture::makeReadyValueFuture(answer)
                                                                  : askRadiometa(name, country);
              })
        .unwrap();
}

QFuture<BroadcastsWithRadiometa::Stations> BroadcastsWithRadiometa::askRadiometa(const QString& name,
                                                                                 const QString& country)
{
    if (!m_deps.mode.radiometaInUse()) {
        return QtFuture::makeReadyValueFuture(Stations(QList<Track>()));
    }
    return m_deps.radiometa(name, country).then(this, [this](const Stations& answer) -> Stations {
        if (!answer || !m_deps.mode.accountSelected()) {
            return answer;
        }
        QList<Track> stations;
        stations.reserve(answer.value().size());
        for (const Track& station : answer.value()) {
            stations.append(asAccountStation(station));
        }
        return stations;
    });
}

} // namespace lmp::core::radiometa
