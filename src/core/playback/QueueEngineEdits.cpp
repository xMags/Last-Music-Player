#include "core/playback/QueueEngine.h"

#include "core/playback/QueueTrackIdentity.h"
#include "core/playback/QueueTrackLists.h"

#include <QSet>
#include <QString>

#include <algorithm>
#include <iterator>
#include <utility>

// The edits of the visible queue. The rest of QueueEngine is in
// QueueEngine.cpp.

namespace lmp::core {

namespace {

// The row autoplay's songs start at; the number of rows when there are none.
[[nodiscard]] qsizetype firstAutoplayRow(const QList<QueueEntry>& visible)
{
    const auto first = std::find_if(visible.cbegin(), visible.cend(),
                                    [](const QueueEntry& entry) { return entry.autoplay; });
    return std::distance(visible.cbegin(), first);
}

} // namespace

QueueEngine QueueEngine::removeVisibleEntry(qsizetype visibleIndex) const
{
    QList<QueueEntry> visible = visibleQueue();
    if (!isQueueIndexInRange(visibleIndex, visible.size())) {
        return *this;
    }
    const QueueEntry entry = visible.takeAt(visibleIndex);
    if (entry.kind == QueueEntryKind::User) {
        QueueState next = m_state;
        next.userQueue.removeAt(entry.sourceIndex);
        return QueueEngine(std::move(next));
    }
    return commitVisibleOrder(queueTracksOf(visible));
}

QueueEngine QueueEngine::restoreVisibleEntry(qsizetype visibleIndex, const QueueEntry& entry) const
{
    const QString identity = queueTrackIdentity(entry.track);
    if (identity.isEmpty() || queueIdentitiesOf(m_state.contextQueue + m_state.userQueue).contains(identity)) {
        return *this;
    }
    if (entry.kind == QueueEntryKind::User) {
        QueueState next = m_state;
        next.userQueue.insert(std::clamp<qsizetype>(visibleIndex, 0, next.userQueue.size()), entry.track);
        return QueueEngine(std::move(next));
    }
    const QList<QueueEntry> visible = visibleQueue();
    const qsizetype firstAutoplay = firstAutoplayRow(visible);
    // Never inside the user queue, never past the end, and in its own part.
    const qsizetype first = entry.autoplay ? firstAutoplay : m_state.userQueue.size();
    const qsizetype last = entry.autoplay ? visible.size() : firstAutoplay;
    QList<Track> restored = queueTracksOf(visible);
    restored.insert(std::clamp(visibleIndex, first, last), entry.track);

    QueueState next = m_state;
    if (entry.autoplay) {
        next.autoplayIdentities.insert(identity);
    }
    return QueueEngine(std::move(next)).commitVisibleOrder(restored);
}

QueueEngine QueueEngine::moveVisibleEntry(qsizetype visibleIndex, QueueDirection delta) const
{
    const QList<QueueEntry> visible = visibleQueue();
    const qsizetype step = delta == QueueDirection::Next ? 1 : -1;
    const qsizetype target = std::max<qsizetype>(0, std::min(visible.size() - 1, visibleIndex + step));
    if (!isQueueIndexInRange(visibleIndex, visible.size()) || target == visibleIndex) {
        return *this;
    }
    const bool joinsAutoplay = visible.at(target).autoplay;
    const bool changesSides = joinsAutoplay != visible.at(visibleIndex).autoplay;
    return placeVisibleEntry(visibleIndex, changesSides ? visibleIndex : target, joinsAutoplay);
}

QueueEngine QueueEngine::moveVisibleEntryTo(qsizetype visibleIndex, qsizetype target) const
{
    const QList<QueueEntry> visible = visibleQueue();
    if (!isQueueIndexInRange(visibleIndex, visible.size()) || !isQueueIndexInRange(target, visible.size())
        || target == visibleIndex) {
        return *this;
    }
    return placeVisibleEntry(visibleIndex, target, visible.at(target).autoplay);
}

QueueEngine QueueEngine::placeVisibleEntry(qsizetype from, qsizetype to, bool joinsAutoplay) const
{
    const QList<QueueEntry> visible = visibleQueue();
    const QueueEntry& moved = visible.at(from);
    QList<Track> reordered = queueTracksOf(visible);
    reordered.move(from, to);

    QueueState next = m_state;
    const QString identity = queueTrackIdentity(moved.track);
    const std::optional<Track> current = currentContextTrack();
    if (current && queueTrackIdentity(*current) == identity) {
        // The list holds each song once, so the current one comes again only as a queued song.
        return commitRows(reordered, std::max(m_state.userQueue.size(), to + 1));
    }
    if (joinsAutoplay) {
        next.autoplayIdentities.insert(identity);
    } else if (moved.autoplay) {
        next.autoplayIdentities.remove(identity);
    }

    qsizetype userCount = m_state.userQueue.size();
    if (joinsAutoplay && moved.kind == QueueEntryKind::User) {
        --userCount;
    } else if (moved.kind == QueueEntryKind::Context && to < userCount) {
        // It joins the queued songs; none of them has to leave for it.
        ++userCount;
    }
    return QueueEngine(std::move(next)).commitRows(reordered, userCount);
}

QueueEngine QueueEngine::commitVisibleOrder(const QList<Track>& visibleTracks) const
{
    return commitRows(visibleTracks, std::min(m_state.userQueue.size(), visibleTracks.size()));
}

QueueEngine QueueEngine::withoutUpcomingAutoplay() const
{
    // Going round (repeat-all), none is set apart, so each is known by its mark.
    const bool goesRound = m_state.repeatMode == RepeatMode::All;
    QList<QueueEntry> kept = visibleQueue();
    kept.removeIf([this, goesRound](const QueueEntry& entry) {
        return entry.autoplay || (goesRound && entry.kind == QueueEntryKind::Context && isFromAutoplay(entry.track));
    });
    QueueState next = m_state;
    next.autoplayIdentities.clear();
    return QueueEngine(std::move(next)).commitVisibleOrder(queueTracksOf(kept));
}

QueueEngine QueueEngine::withoutUpcomingOwn() const
{
    QList<QueueEntry> kept = visibleQueue();
    kept.removeIf([](const QueueEntry& entry) { return !entry.autoplay; });
    return commitRows(queueTracksOf(kept), 0);
}

QueueEngine QueueEngine::commitRows(const QList<Track>& visibleTracks, qsizetype userCount) const
{
    const QList<Track> userQueue = uniqueQueueTracks(visibleTracks.first(userCount));
    const std::optional<Track> current = currentContextTrack();
    QList<Track> future;
    for (const Track& track : uniqueQueueTracks(visibleTracks.sliced(userCount))) {
        if (!current || queueTrackIdentity(track) != queueTrackIdentity(*current)) {
            future.append(track);
        }
    }

    // Played songs keep their place before the current one, in the order
    // they played (with shuffle on, that is the shuffle order, not the
    // list's), except those the new order moved ahead. With repeat-all they
    // all come round again, so the visible list already holds every one.
    QList<Track> prior;
    if (m_state.repeatMode != RepeatMode::All && current) {
        const QSet<QString> moved = queueIdentitiesOf(userQueue + future);
        const QList<qsizetype> order = playOrder();
        const qsizetype currentPosition = std::max<qsizetype>(0, order.indexOf(m_state.contextIndex));
        for (qsizetype position = 0; position < currentPosition; ++position) {
            const Track& track = m_state.contextQueue.at(order.at(position));
            if (!moved.contains(queueTrackIdentity(track))) {
                prior.append(track);
            }
        }
    }
    const qsizetype contextIndex = current ? prior.size() : -1;
    QList<Track> contextQueue = current ? prior + QList<Track>{*current} + future : future;

    QueueEngine rebuilt = create(contextQueue, contextIndex, userQueue, Shuffle::Off, m_state.repeatMode);
    rebuilt.m_state.autoplayIdentities = m_state.autoplayIdentities & queueIdentitiesOf(rebuilt.m_state.contextQueue);
    // Without a current song the first one is still to come.
    rebuilt.m_state.contextIndex = contextIndex;
    rebuilt.m_state.shuffle = m_state.shuffle;
    if (m_state.shuffle) {
        // The order just committed is the play order from now on.
        rebuilt.m_state.shuffleOrder = canonicalQueueOrder(rebuilt.m_state.contextQueue.size());
    }
    return rebuilt;
}

QueueEngine QueueEngine::withoutTracks(const std::function<bool(const Track&)>& drop) const
{
    QueueState next = m_state;
    next.userQueue.removeIf(drop);

    // Where each context song lands once the dropped ones are gone; -1 for a
    // dropped song.
    const qsizetype size = m_state.contextQueue.size();
    QList<qsizetype> landing(size, -1);
    next.contextQueue.clear();
    for (qsizetype index = 0; index < size; ++index) {
        const Track& track = m_state.contextQueue.at(index);
        if (index == m_state.contextIndex || !drop(track)) {
            landing[index] = next.contextQueue.size();
            next.contextQueue.append(track);
        }
    }
    next.contextIndex = isQueueIndexInRange(m_state.contextIndex, size) ? landing.at(m_state.contextIndex) : -1;
    next.shuffleOrder.clear();
    for (const qsizetype index : m_state.shuffleOrder) {
        if (isQueueIndexInRange(index, size) && landing.at(index) >= 0) {
            next.shuffleOrder.append(landing.at(index));
        }
    }
    next.autoplayIdentities.intersect(queueIdentitiesOf(next.contextQueue));
    if (next == m_state) {
        return *this;
    }
    return fromState(std::move(next));
}

QueueEngine QueueEngine::withUpdatedTracks(const std::function<void(Track&)>& update) const
{
    QueueState next = m_state;
    std::for_each(next.contextQueue.begin(), next.contextQueue.end(), update);
    std::for_each(next.userQueue.begin(), next.userQueue.end(), update);
    return fromState(std::move(next));
}

QList<Track> QueueEngine::mergeRemoteUpcoming(const QList<Track>& visible, const QList<Track>& desired,
                                              const QSet<QString>& seenIdentities)
{
    if (desired.isEmpty()) {
        return {};
    }
    QSet<QString> listed;
    for (const Track& track : desired) {
        listed.insert(queueTrackIdentity(track));
    }
    QList<Track> merged = desired;
    for (const Track& track : visible) {
        const QString identity = queueTrackIdentity(track);
        if (!seenIdentities.contains(identity) && !listed.contains(identity)) {
            merged.append(track);
        }
    }
    return merged;
}

} // namespace lmp::core
