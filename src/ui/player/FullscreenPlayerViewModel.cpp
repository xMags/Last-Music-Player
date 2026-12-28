#include "ui/player/FullscreenPlayerViewModel.h"

#include <QLatin1StringView>
#include <QStringList>

#include "core/addon/AddonSongIdentity.h"
#include "core/playback/PlayerController.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"
#include "core/text/StoredTexts.h"
#include "ui/shell/ShellLayoutViewModel.h"
#include "ui/toasts/ToastQueue.h"

namespace lmp::ui {

namespace {

namespace keys = core::settings::keys;

constexpr QLatin1StringView kLyrics{"lyrics"};
constexpr QLatin1StringView kQueue{"queue"};
constexpr QLatin1StringView kNone{"none"};

} // namespace

FullscreenPlayerViewModel::FullscreenPlayerViewModel(core::PlayerController& player, core::SettingsStore& settings,
                                                     ShellLayoutViewModel& layout, ToastQueue& toasts,
                                                     QObject* parent)
    : QObject(parent)
    , m_player(player)
    , m_settings(settings)
    , m_layout(layout)
    , m_toasts(toasts)
    , m_panel(panelFromSetting(settings.string(keys::FullscreenPanel, QString(kLyrics))))
{
    connect(&m_layout, &ShellLayoutViewModel::changed, this, &FullscreenPlayerViewModel::panelChanged);
    connect(&m_player, &core::PlayerController::currentTrackChanged, this, [this]() {
        if (!m_player.currentTrack()) {
            setOpen(false);
        }
        emit trackChanged();
        emit panelChanged();
    });
    connect(&m_player, &core::PlayerController::trackDetailsChanged, this, &FullscreenPlayerViewModel::trackChanged);
}

FullscreenPlayerViewModel::Panel FullscreenPlayerViewModel::panel() const
{
    return m_panel == Panel::Lyrics && !hasLyrics() ? Panel::Queue : m_panel;
}

bool FullscreenPlayerViewModel::hasLyrics() const
{
    const std::optional<core::Track>& track = m_player.currentTrack();
    return !track || !core::addon::isEpisode(*track);
}

bool FullscreenPlayerViewModel::panelFits() const
{
    return m_layout.windowWidth() > SidePanelHiddenMaxWidth;
}

QString FullscreenPlayerViewModel::albumLine() const
{
    const std::optional<core::Track>& track = m_player.currentTrack();
    // An episode's show is named beside it already.
    if (!track || core::addon::isEpisode(*track)) {
        return {};
    }
    QStringList parts;
    const QString album = core::text::shownText(track->album.trimmed());
    if (!album.isEmpty()) {
        parts.append(album);
    }
    if (track->year > 0) {
        parts.append(QString::number(track->year));
    }
    return parts.join(QStringLiteral(" · "));
}

void FullscreenPlayerViewModel::openPlayer()
{
    if (!m_player.currentTrack()) {
        m_toasts.show(tr("Play something first."));
        return;
    }
    setOpen(true);
}

void FullscreenPlayerViewModel::close()
{
    setOpen(false);
}

void FullscreenPlayerViewModel::toggle()
{
    if (m_open) {
        close();
    } else {
        openPlayer();
    }
}

void FullscreenPlayerViewModel::pickLyrics()
{
    pick(Panel::Lyrics);
}

void FullscreenPlayerViewModel::pickQueue()
{
    pick(Panel::Queue);
}

void FullscreenPlayerViewModel::toggleStations()
{
    m_wantsStations = !m_wantsStations;
    emit panelChanged();
}

FullscreenPlayerViewModel::Panel FullscreenPlayerViewModel::panelFromSetting(const QString& value)
{
    if (value == kQueue) {
        return Panel::Queue;
    }
    if (value == kNone) {
        return Panel::None;
    }
    return Panel::Lyrics;
}

QString FullscreenPlayerViewModel::settingForPanel(Panel panel)
{
    switch (panel) {
    case Panel::Queue:
        return QString(kQueue);
    case Panel::None:
        return QString(kNone);
    case Panel::Lyrics:
        break;
    }
    return QString(kLyrics);
}

void FullscreenPlayerViewModel::pick(Panel panel)
{
    const Panel next = this->panel() == panel ? Panel::None : panel;
    m_panel = next;
    m_settings.setString(keys::FullscreenPanel, settingForPanel(next));
    emit panelChanged();
}

void FullscreenPlayerViewModel::setOpen(bool open)
{
    if (open == m_open) {
        return;
    }
    if (open) {
        emit aboutToOpen();
    }
    m_open = open;
    emit openChanged();
}

} // namespace lmp::ui
