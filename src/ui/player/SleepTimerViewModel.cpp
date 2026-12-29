#include "ui/player/SleepTimerViewModel.h"

#include "core/model/SongLength.h"
#include "core/playback/SleepTimer.h"
#include "ui/player/PlayerBarViewModel.h"

#include <QList>

#include <utility>

namespace lmp::ui {

SleepTimerViewModel::SleepTimerViewModel(core::SleepTimer& timer, PlayerBarViewModel& player)
    : m_timer(timer)
    , m_player(player)
{
    connect(&m_timer, &core::SleepTimer::changed, this, &SleepTimerViewModel::choiceChanged);
    connect(&m_timer, &core::SleepTimer::changed, this, &SleepTimerViewModel::timeChanged);
    connect(&m_timer, &core::SleepTimer::countdownChanged, this, &SleepTimerViewModel::timeChanged);
    connect(&m_player, &PlayerBarViewModel::trackChanged, this, &SleepTimerViewModel::timeChanged);
}

bool SleepTimerViewModel::active() const
{
    return m_timer.active();
}

QString SleepTimerViewModel::remaining() const
{
    return m_timer.minutes() ? core::clockText(m_timer.remainingSeconds()) : QString();
}

QString SleepTimerViewModel::description() const
{
    if (m_timer.stopsAtEnd()) {
        return m_player.episode() ? tr("Sleep timer, stops at the end of the episode")
                                  : tr("Sleep timer, stops at the end of the song");
    }
    if (m_timer.minutes()) {
        return tr("Sleep timer, %1 min left").arg((m_timer.remainingSeconds() + 59) / 60);
    }
    return tr("Sleep timer");
}

void SleepTimerViewModel::prepareMenu()
{
    QList<MenuItemListModel::Item> items;
    const auto check = [](bool selected) { return selected ? QStringLiteral("check") : QString(); };
    for (const int minutes : core::SleepTimer::Durations) {
        items.append({.id = QString::number(minutes),
                      .label = minutes == 60 ? tr("1 hour") : tr("%1 minutes").arg(minutes),
                      .iconName = check(m_timer.minutes() == minutes)});
    }
    if (!m_player.live()) {
        items.append({.id = QStringLiteral("end"),
                      .label = m_player.episode() ? tr("End of episode") : tr("End of song"),
                      .iconName = check(m_timer.stopsAtEnd())});
    }
    if (active()) {
        items.append({.id = QStringLiteral("off"), .label = tr("Turn off"), .iconName = {}, .separatorBefore = true});
    }
    m_menu.setItems(std::move(items));
}

void SleepTimerViewModel::choose(const QString& id)
{
    if (id == QStringLiteral("off")) {
        m_timer.cancel();
    } else if (id == QStringLiteral("end")) {
        if (!m_player.live()) {
            m_timer.stopAtEnd();
        }
    } else {
        m_timer.start(id.toInt());
    }
}

} // namespace lmp::ui
