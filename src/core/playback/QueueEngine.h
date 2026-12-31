#pragma once

#include "core/model/Track.h"
#include "core/playback/QueueShuffle.h"
#include "core/playback/QueueSnapshot.h"
#include "core/playback/QueueTypes.h"

#include <QList>
#include <QSet>
#include <QString>
#include <QtGlobal>

#include <functional>
#include <optional>

namespace lmp::core {

struct QueueAdvance;

// The play queue as a value: every operation is const and returns the new
// queue, leaving this one unchanged, so a caller can compare before and after
// or drop a result. Songs are told apart by queueTrackIdentity; songs without
// an identity and repeated songs are dropped wherever a list comes in.
// Operations that shuffle take the generator to draw from.
//
// No I/O, no signals. A value is safe to read from several threads; it is
// not changed in place.
class QueueEngine final {
public:
    // An empty queue: no context, no user queue, shuffle and repeat off.
    QueueEngine() = default;

    // A fresh queue. Repeated songs are dropped and the index is clamped into
    // the context (-1 when it is empty). With shuffle on, the order is drawn
    // anchored on the current song.
    [[nodiscard]] static QueueEngine create(const QList<Track>& contextQueue = {}, qsizetype contextIndex = -1,
                                            const QList<Track>& userQueue = {}, Shuffle shuffle = Shuffle::Off,
                                            RepeatMode repeatMode = RepeatMode::Off,
                                            const QueueRandom& random = systemQueueRandom());
    // Takes a state as it is. Only a shuffle order that is not a permutation
    // of the context is replaced by an empty one (that is, "not in use"), so
    // no operation can read outside the context.
    [[nodiscard]] static QueueEngine fromState(QueueState state);
    // A queue from a saved snapshot, keeping its saved play order: a shuffled
    // queue continues in that order instead of shuffling again.
    [[nodiscard]] static QueueEngine restored(const QueueSnapshot& snapshot, Shuffle shuffle, RepeatMode repeatMode);

    [[nodiscard]] const QueueState& state() const noexcept { return m_state; }
    // The current song in the context, if the index points into it.
    [[nodiscard]] std::optional<Track> currentContextTrack() const;
    // The songs still to play: the user queue, then the context after the
    // current song in play order. With repeat-all the context wraps round to
    // the song before the current one, and has no part that is autoplay's own.
    [[nodiscard]] QList<QueueEntry> visibleQueue() const;
    // The context songs before the current one, in play order.
    [[nodiscard]] QList<Track> passedContext() const;
    // How many songs are still to play, without wrapping for repeat-all.
    [[nodiscard]] qsizetype upcomingCount() const;

    // A new context starting at `selectedIndex`. The user queue, shuffle and
    // repeat stay; a shuffled context gets a fresh order.
    [[nodiscard]] QueueEngine replaceContext(const QList<Track>& tracks, qsizetype selectedIndex,
                                             const QueueRandom& random = systemQueueRandom()) const;
    // One step. Going forward the user queue comes first. A manual step wraps
    // round at either end; an automatic one ends the queue at the end unless
    // repeat-all is on, and replays the current song with repeat-one.
    [[nodiscard]] QueueAdvance advance(QueueDirection direction, AdvanceTrigger trigger,
                                       const QueueRandom& random = systemQueueRandom()) const;
    // Puts `tracks` at the front of the user queue; a song already in it
    // moves to the front instead of appearing twice.
    [[nodiscard]] QueueEngine insertPlayNext(const QList<Track>& tracks) const;
    // Adds `tracks` at the end of the user queue, skipping songs already in it.
    [[nodiscard]] QueueEngine appendUserQueue(const QList<Track>& tracks) const;
    // On: a fresh order anchored on the current song. Off: the shuffled order
    // becomes the context's own order, so nothing played or upcoming moves.
    [[nodiscard]] QueueEngine withShuffle(Shuffle shuffle, const QueueRandom& random = systemQueueRandom()) const;
    [[nodiscard]] QueueEngine withRepeatMode(RepeatMode repeatMode) const;
    // Adds at most MaximumAutoplayTracks songs that are in neither queue to
    // the end of the context (and of the shuffle order, when it is in use).
    // They stay behind the listener's own songs, also in a shuffled order.
    [[nodiscard]] QueueEngine appendAutoplayTracks(const QList<Track>& tracks) const;
    // The same songs at the end, as the listener's own (a mix they started).
    [[nodiscard]] QueueEngine appendContextTracks(const QList<Track>& tracks) const;
    // Leaves out the upcoming songs autoplay added; all others are the listener's.
    [[nodiscard]] QueueEngine withoutUpcomingAutoplay() const;
    // Leaves out the listener's upcoming songs; autoplay's follow the current one.
    [[nodiscard]] QueueEngine withoutUpcomingOwn() const;

    // Edits of the visible queue, by visible row (QueueEngineEdits.cpp). An
    // index outside it, or a move past either end, returns the queue unchanged.
    [[nodiscard]] QueueEngine removeVisibleEntry(qsizetype visibleIndex) const;
    // Puts a removed entry back near `visibleIndex`, clamped so a user entry
    // stays in the user queue and a context entry stays after it. Unchanged
    // when the song is already back in either queue.
    [[nodiscard]] QueueEngine restoreVisibleEntry(qsizetype visibleIndex, const QueueEntry& entry) const;
    // One place up or down; at the border between the listener's songs and
    // autoplay's the song changes sides instead.
    [[nodiscard]] QueueEngine moveVisibleEntry(qsizetype visibleIndex, QueueDirection delta) const;
    // Moves a row to `target`. It belongs to the part it lands in: the
    // listener's songs or autoplay's.
    [[nodiscard]] QueueEngine moveVisibleEntryTo(qsizetype visibleIndex, qsizetype target) const;
    // Rebuilds both queues from a reordered visible list. The first rows (as
    // many as the user queue had) become the user queue, the rest follow the
    // current song. Played songs stay before it unless repeat-all is on or
    // they were moved. A shuffled queue keeps the new order as its play order.
    [[nodiscard]] QueueEngine commitVisibleOrder(const QList<Track>& visibleTracks) const;
    // Leaves out every song `drop` picks, from the user queue and from the
    // whole context, played songs included. The current context song always
    // stays (a caller that cannot keep it stops it instead). The rest keep
    // their order, a shuffled context its play order.
    [[nodiscard]] QueueEngine withoutTracks(const std::function<bool(const Track&)>& drop) const;

    // The same queue with every song passed through `update`, which may change
    // what a song shows (its cover, its album) but not which song it is.
    [[nodiscard]] QueueEngine withUpdatedTracks(const std::function<void(Track&)>& update) const;

    // Up Next after another device's "set upcoming", for a queue that device
    // saw only part of. `seenIdentities` (queueTrackIdentity) are the songs of
    // the last report, all it can know; `desired` replaces those, and the
    // songs it never saw stay after them, since leaving out a song it could
    // not see is not asking to remove it. An empty `desired` is Clear, which
    // does mean everything. Feed the result to commitVisibleOrder.
    [[nodiscard]] static QList<Track> mergeRemoteUpcoming(const QList<Track>& visible, const QList<Track>& desired,
                                                          const QSet<QString>& seenIdentities);

    // The queue in play order within `limits`, for saving.
    [[nodiscard]] QueueSnapshot snapshot(const QueueSnapshotLimits& limits) const;

    static constexpr qsizetype MaximumAutoplayTracks = 20;

    friend bool operator==(const QueueEngine&, const QueueEngine&) = default;

private:
    explicit QueueEngine(QueueState state);

    // The context indices in play order: the shuffle order when in use,
    // otherwise 0 .. n-1.
    [[nodiscard]] QList<qsizetype> playOrder() const;
    [[nodiscard]] bool isFromAutoplay(const Track& track) const;
    // Marks the run of autoplay's songs at the end of `entries`.
    void markAutoplayRows(QList<QueueEntry>& entries) const;
    // A fresh order anchored on the current song, autoplay's songs last.
    [[nodiscard]] static QList<qsizetype> freshShuffleOrder(const QueueState& state, const QueueRandom& random);
    [[nodiscard]] QueueEngine withAppended(const QList<Track>& tracks, bool fromAutoplay) const;
    [[nodiscard]] QueueEngine placeVisibleEntry(qsizetype from, qsizetype to, bool joinsAutoplay) const;
    // commitVisibleOrder with the first `userCount` rows as the user queue.
    [[nodiscard]] QueueEngine commitRows(const QList<Track>& visibleTracks, qsizetype userCount) const;

    QueueState m_state;
};

// The result of QueueEngine::advance: the queue after the step, and the song
// to play, which is empty exactly when `ended` is true.
struct QueueAdvance {
    QueueEngine queue;
    std::optional<Track> track;
    bool ended = false;
};

} // namespace lmp::core
