#include "core/playback/AutoplayService.h"

#include "core/addon/AddonSongIdentity.h"
#include "core/library/SameSong.h"
#include "core/playback/QueueTrackIdentity.h"
#include "core/playback/QueueTrackLists.h"

#include <algorithm>
#include <utility>

namespace lmp::core {

AutoplayService::AutoplayService(AutoplayQueue& queue, AutoplaySource source, QObject* parent)
    : QObject(parent)
    , m_queue(queue)
    , m_source(std::move(source))
{
}

bool AutoplayService::owns(std::uint64_t epoch) const
{
    return epoch == m_epoch && m_queue.autoplay() && m_queue.repeatOff();
}

void AutoplayService::invalidate()
{
    ++m_epoch;
    m_resumeWhenReady = false;
    if (m_inFlight) {
        m_inFlight.reset();
        emit loadingChanged();
    }
}

void AutoplayService::contextReplaced()
{
    invalidate();
    m_seen.clear();
}

void AutoplayService::autoplaySwitched()
{
    invalidate();
    m_seen.clear();
}

QList<Track> AutoplayService::fresh(const QList<Track>& candidates, const Track& seed) const
{
    // Rebuilt after every wait, so a song queued meanwhile is not added again.
    QList<Track> known = m_queue.queuedTracks();
    known.append(seed);
    if (m_source.history) {
        known.append(m_source.history());
    }
    QSet<QString> existing = m_seen;
    QSet<QString> existingNames;
    for (const Track& track : std::as_const(known)) {
        existing.insert(queueTrackIdentity(track));
        existingNames.insert(songNameKey(track.title, track.artist));
    }
    QList<Track> result;
    for (const Track& track : uniqueQueueTracks(candidates)) {
        if (result.size() == MaximumTracks) {
            break;
        }
        const bool playable = !track.unavailable
            && (!track.catalogId.isEmpty() || !track.sourceUrl.isEmpty() || !track.streamUrl.isEmpty());
        const QString identity = queueTrackIdentity(track);
        // Every addon has its own id for a song, so ids alone would bring back
        // one that was just played from elsewhere.
        const QString name = songNameKey(track.title, track.artist);
        const bool isKnownByName = addon::isAddonSong(track) && existingNames.contains(name);
        if (playable && !identity.isEmpty() && !existing.contains(identity) && !isKnownByName) {
            existingNames.insert(name);
            result.append(track);
        }
    }
    return result;
}

void AutoplayService::gather(const Track& seed, std::function<bool()> stillWanted,
                             std::function<void(QList<Track>)> done)
{
    const auto bySearch = [this, seed, stillWanted, done]() {
        const QString query = !seed.artist.trimmed().isEmpty() ? seed.artist.trimmed() : seed.title.trimmed();
        if (!m_source.search || query.isEmpty()) {
            done({});
            return;
        }
        m_source.search(query).then(this, [this, seed, stillWanted, done](const Result<QList<Track>>& found) {
            if (!stillWanted()) {
                return;
            }
            done(found ? fresh(found.value(), seed) : QList<Track>());
        });
    };
    const bool knowsRelated = m_source.knowsRelated ? m_source.knowsRelated(seed) : !seed.sourceUrl.isEmpty();
    if (!knowsRelated || !m_source.related) {
        bySearch();
        return;
    }
    m_source.related(seed).then(this, [this, seed, stillWanted, done, bySearch](const Result<QList<Track>>& related) {
        if (!stillWanted()) {
            return;
        }
        // An older service has no related songs; search instead.
        const QList<Track> found = related ? fresh(related.value(), seed) : QList<Track>();
        if (!found.isEmpty()) {
            done(found);
            return;
        }
        bySearch();
    });
}

void AutoplayService::extensionWanted(bool queueEnded)
{
    const std::optional<Track> seed = m_queue.currentTrack();
    if (!seed || !m_queue.autoplay() || !m_queue.repeatOff()) {
        return;
    }
    if (addon::isEpisode(*seed) || addon::isStation(*seed)) {
        return;
    }
    if (m_inFlight && *m_inFlight == m_epoch) {
        m_resumeWhenReady = m_resumeWhenReady || queueEnded;
        return;
    }
    const qsizetype added = m_queue.upcomingAutoplayCount();
    const qsizetype own = m_queue.upcomingCount() - added;
    if (added > TopUpThreshold || own > OwnSongsAhead) {
        return;
    }
    m_resumeWhenReady = m_resumeWhenReady || queueEnded;
    const std::uint64_t epoch = m_epoch;
    m_inFlight = epoch;
    emit loadingChanged();
    gather(
        *seed, [this, epoch]() { return owns(epoch); },
        [this, epoch](const QList<Track>& found) {
            const qsizetype room = std::max<qsizetype>(0, MaximumTracks - m_queue.upcomingAutoplayCount());
            const QList<Track> tracks = found.first(std::min(found.size(), room));
            for (const Track& track : tracks) {
                m_seen.insert(queueTrackIdentity(track));
            }
            // Forgotten even without songs: a later answer must not start one.
            const bool resume = std::exchange(m_resumeWhenReady, false);
            finish(epoch);
            if (!tracks.isEmpty()) {
                m_queue.appendAutoplayTracks(tracks, resume);
            }
        });
}

void AutoplayService::finish(std::uint64_t epoch)
{
    if (m_inFlight && *m_inFlight == epoch) {
        m_inFlight.reset();
        emit loadingChanged();
    }
}

void AutoplayService::startMix(const Track& track)
{
    if (track.unavailable) {
        return;
    }
    // Playing it replaces the queue (contextReplaced); with autoplay on,
    // the top-up that follows fills the queue.
    m_queue.playAlone(track);
    if (m_queue.autoplay() && m_queue.repeatOff()) {
        return;
    }
    const std::uint64_t epoch = m_epoch;
    const QString identity = queueTrackIdentity(track);
    const auto stillThisMix = [this, epoch, identity]() {
        const std::optional<Track> current = m_queue.currentTrack();
        return epoch == m_epoch && current && queueTrackIdentity(*current) == identity;
    };
    gather(track, stillThisMix, [this](const QList<Track>& tracks) {
        if (tracks.isEmpty()) {
            emit mixFoundNothing();
            return;
        }
        for (const Track& added : tracks) {
            m_seen.insert(queueTrackIdentity(added));
        }
        m_queue.appendAutoplayTracks(tracks, false);
    });
}

} // namespace lmp::core
