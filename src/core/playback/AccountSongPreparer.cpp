#include "core/playback/AccountSongPreparer.h"

#include "core/playback/AccountTrackSourceResolver.h"
#include "core/playback/PlayerController.h"

#include <QList>

#include <algorithm>

namespace lmp::core {

AccountSongPreparer::AccountSongPreparer(PlayerController& player, AccountTrackSourceResolver& resolver,
                                         QObject* parent)
    : QObject(parent)
    , m_player(player)
    , m_resolver(resolver)
{
    m_settled.setSingleShot(true);
    connect(&m_settled, &QTimer::timeout, this, &AccountSongPreparer::prepareUpcoming);
    connect(&m_player, &PlayerController::currentTrackChanged, this, [this]() { m_told.clear(); });
    connect(&m_player, &PlayerController::stateChanged, &m_settled, qOverload<>(&QTimer::start));
    connect(&m_player, &PlayerController::queueChanged, &m_settled, qOverload<>(&QTimer::start));
}

void AccountSongPreparer::prepareUpcoming()
{
    // Not before the song plays: the one that someone waits for comes first.
    if (m_player.state() != PlayerController::State::Playing) {
        return;
    }

    const QList<QueueEntry> queue = m_player.visibleQueue();
    for (qsizetype index = 0; index < std::min(Lookahead, queue.size()); ++index) {
        const Track& track = queue.at(index).track;
        if (track.isRemote() && !track.offline && !m_told.contains(track.sourceUrl)) {
            m_told.insert(track.sourceUrl);
            m_resolver.prepare(track);
        }
    }
}

} // namespace lmp::core
