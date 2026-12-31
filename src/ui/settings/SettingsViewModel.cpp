#include "ui/settings/SettingsViewModel.h"

#include <QColor>
#include <QDateTime>
#include <QLocale>

#include <chrono>

#include "core/account/ProfileIdentity.h"
#include "core/mode/ModeService.h"
#include "core/mode/SourceMode.h"
#include "core/playback/PlayerController.h"
#include "core/presence/PresenceCard.h"
#include "core/settings/AppearanceSettings.h"
#include "core/settings/PreferenceDefaults.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"
#include "ui/theme/ThemePalette.h"

namespace lmp::ui {

namespace {

namespace keys = core::settings::keys;

// The defaults earlier versions read with.
constexpr bool GaplessByDefault = true;
constexpr bool ShowAlbumArtByDefault = true;
constexpr bool MediaControlsByDefault = true;
constexpr int CloseToTray = 0;
constexpr int CloseQuits = 1;


} // namespace

SettingsViewModel::SettingsViewModel(core::SettingsStore& settings, core::PlayerController& player,
                                     const core::mode::ModeService& mode, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
    , m_player(player)
    , m_mode(mode)
{
    connect(&m_mode, &core::mode::ModeService::changed, this, &SettingsViewModel::preferencesChanged);
    // Any key may back a row, and the store says "all of them" after a
    // reset or reload, so every change refreshes the rows.
    connect(&m_settings, &core::SettingsStore::changed, this, &SettingsViewModel::preferencesChanged);
    connect(&m_player, &core::PlayerController::autoplayChanged, this, &SettingsViewModel::preferencesChanged);
    m_snoozeEnd.setSingleShot(true);
    connect(&m_snoozeEnd, &QTimer::timeout, this, &SettingsViewModel::preferencesChanged);
    connect(&m_settings, &core::SettingsStore::changed, this, [this](const QString& key) {
        if (key.isEmpty() || key == keys::DiscordSnoozeUntil) {
            armSnoozeEnd();
        }
    });
    armSnoozeEnd();
}

void SettingsViewModel::armSnoozeEnd()
{
    m_snoozeEnd.stop();
    const qint64 until = core::presence::presenceVisibilityFrom(m_settings).snoozeUntil;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (until > now) {
        // Half a second after the end, as the reference redraws.
        m_snoozeEnd.start(std::chrono::milliseconds((until - now) * 1000 + 500));
    }
}

bool SettingsViewModel::discordShowSong() const
{
    return core::presence::presenceOptionsFrom(m_settings).showSong;
}

void SettingsViewModel::setDiscordShowSong(bool show)
{
    if (discordShowSong() == show && m_settings.contains(keys::DiscordShowSong)) {
        return;
    }
    m_settings.setBoolean(keys::DiscordShowSong, show);
}

int SettingsViewModel::discordLayout() const
{
    return core::presence::presenceOptionsFrom(m_settings).layout == core::presence::PresenceLayout::TitleArtistThenAlbum
        ? 1
        : 0;
}

void SettingsViewModel::setDiscordLayout(int index)
{
    if (index != 0 && index != 1) {
        return;
    }
    const QString stored = core::presence::storedLayout(index == 1 ? core::presence::PresenceLayout::TitleArtistThenAlbum
                                                                   : core::presence::PresenceLayout::TitleThenArtist);
    if (m_settings.string(keys::DiscordLayout) == stored) {
        return;
    }
    m_settings.setString(keys::DiscordLayout, stored);
}

QStringList SettingsViewModel::discordLayoutChoices() const
{
    return {tr("Title, then artist"), tr("Title · artist, then album")};
}

int SettingsViewModel::discordWhenPaused() const
{
    switch (core::presence::presenceVisibilityFrom(m_settings).whenPaused) {
    case core::presence::PausedBehavior::HideAfterDelay:
        return 1;
    case core::presence::PausedBehavior::Hide:
        return 2;
    case core::presence::PausedBehavior::Show:
        break;
    }
    return 0;
}

void SettingsViewModel::setDiscordWhenPaused(int index)
{
    if (index < 0 || index > 2) {
        return;
    }
    const core::presence::PausedBehavior behavior = index == 1 ? core::presence::PausedBehavior::HideAfterDelay
        : index == 2                                            ? core::presence::PausedBehavior::Hide
                                                                : core::presence::PausedBehavior::Show;
    const QString stored = core::presence::storedPausedBehavior(behavior);
    if (m_settings.string(keys::DiscordWhenPaused) == stored) {
        return;
    }
    m_settings.setString(keys::DiscordWhenPaused, stored);
}

QStringList SettingsViewModel::discordWhenPausedChoices() const
{
    return {tr("Keep showing"), tr("Hide after 5 minutes"), tr("Hide right away")};
}

bool SettingsViewModel::discordShowCastDevice() const
{
    return core::presence::presenceOptionsFrom(m_settings).showCastDevice;
}

void SettingsViewModel::setDiscordShowCastDevice(bool show)
{
    if (discordShowCastDevice() == show && m_settings.contains(keys::DiscordShowCastDevice)) {
        return;
    }
    m_settings.setBoolean(keys::DiscordShowCastDevice, show);
}

bool SettingsViewModel::discordSnoozed() const
{
    return core::presence::presenceVisibilityFrom(m_settings).snoozeUntil > QDateTime::currentSecsSinceEpoch();
}

QString SettingsViewModel::discordSnoozeEnd() const
{
    if (!discordSnoozed()) {
        return {};
    }
    const QDateTime end = QDateTime::fromSecsSinceEpoch(core::presence::presenceVisibilityFrom(m_settings).snoozeUntil);
    return QLocale::system().toString(end.time(), QLocale::ShortFormat);
}

void SettingsViewModel::pauseDiscordSharing()
{
    m_settings.setNumber(keys::DiscordSnoozeUntil,
                         static_cast<double>(QDateTime::currentSecsSinceEpoch() + core::presence::SharingPauseSeconds));
}

void SettingsViewModel::resumeDiscordSharing()
{
    m_settings.setNumber(keys::DiscordSnoozeUntil, 0.0);
}

QString SettingsViewModel::theme() const
{
    return core::settings::storedThemeChoice(core::settings::themeChoiceFromStored(m_settings.string(keys::Theme)));
}

void SettingsViewModel::setTheme(const QString& theme)
{
    const QString stored = core::settings::storedThemeChoice(core::settings::themeChoiceFromStored(theme));
    if (m_settings.string(keys::Theme) == stored) {
        return;
    }
    m_settings.setString(keys::Theme, stored);
}

QString SettingsViewModel::windowBackdrop() const
{
    return core::settings::storedBackdropChoice(
        core::settings::backdropChoiceFromStored(m_settings.string(keys::WindowBackdrop)));
}

void SettingsViewModel::setWindowBackdrop(const QString& backdrop)
{
    const QString stored = core::settings::storedBackdropChoice(core::settings::backdropChoiceFromStored(backdrop));
    if (m_settings.string(keys::WindowBackdrop) == stored) {
        return;
    }
    m_settings.setString(keys::WindowBackdrop, stored);
}

int SettingsViewModel::accentIndex() const
{
    return core::settings::accentChoiceFromStored(m_settings.string(keys::AccentColor));
}

void SettingsViewModel::setAccentIndex(int index)
{
    if (index < 0 || index >= core::settings::AccentChoiceCount) {
        return;
    }
    const QString stored = core::settings::storedAccentChoice(index);
    if (m_settings.string(keys::AccentColor) == stored) {
        return;
    }
    m_settings.setString(keys::AccentColor, stored);
}

QVariantList SettingsViewModel::accentSeeds() const
{
    QVariantList seeds;
    for (const BrandAccent& accent : brandAccents()) {
        seeds.append(QVariant::fromValue(accent.seed));
    }
    return seeds;
}

QStringList SettingsViewModel::accentNames() const
{
    return {tr("Teal"), tr("Purple"), tr("Coral"), tr("Green"), tr("Amber")};
}

bool SettingsViewModel::autoplay() const
{
    return m_player.autoplay();
}

void SettingsViewModel::setAutoplay(bool autoplay)
{
    if (m_player.autoplay() == autoplay) {
        return;
    }
    // Through the player, which keeps the value it acts on.
    m_player.setAutoplay(autoplay);
}

bool SettingsViewModel::gapless() const
{
    return m_settings.boolean(keys::Gapless, GaplessByDefault);
}

void SettingsViewModel::setGapless(bool gapless)
{
    if (this->gapless() == gapless && m_settings.contains(keys::Gapless)) {
        return;
    }
    m_settings.setBoolean(keys::Gapless, gapless);
}

bool SettingsViewModel::evenVolume() const
{
    return m_settings.boolean(keys::EvenVolume, false);
}

void SettingsViewModel::setEvenVolume(bool enabled)
{
    m_settings.setBoolean(keys::EvenVolume, enabled);
}

bool SettingsViewModel::skipTalking() const
{
    return m_settings.boolean(keys::SkipTalking, true);
}

void SettingsViewModel::setSkipTalking(bool enabled)
{
    m_settings.setBoolean(keys::SkipTalking, enabled);
}

bool SettingsViewModel::dataSaver() const
{
    return m_settings.boolean(keys::DataSaver, false);
}

void SettingsViewModel::setDataSaver(bool enabled)
{
    if (dataSaver() == enabled && m_settings.contains(keys::DataSaver)) {
        return;
    }
    m_settings.setBoolean(keys::DataSaver, enabled);
}

bool SettingsViewModel::discordPresence() const
{
    return m_settings.boolean(keys::DiscordPresence, false);
}

void SettingsViewModel::setDiscordPresence(bool enabled)
{
    if (discordPresence() == enabled && m_settings.contains(keys::DiscordPresence)) {
        return;
    }
    m_settings.setBoolean(keys::DiscordPresence, enabled);
}

bool SettingsViewModel::showAlbumArt() const
{
    return m_settings.boolean(keys::ShowAlbumArt, ShowAlbumArtByDefault);
}

void SettingsViewModel::setShowAlbumArt(bool show)
{
    if (showAlbumArt() == show && m_settings.contains(keys::ShowAlbumArt)) {
        return;
    }
    m_settings.setBoolean(keys::ShowAlbumArt, show);
}

bool SettingsViewModel::largeQueueCover() const
{
    return m_settings.boolean(keys::LargeQueueCover, false);
}

void SettingsViewModel::setLargeQueueCover(bool large)
{
    if (largeQueueCover() == large && m_settings.contains(keys::LargeQueueCover)) {
        return;
    }
    m_settings.setBoolean(keys::LargeQueueCover, large);
}

bool SettingsViewModel::mediaControls() const
{
    return m_settings.boolean(keys::WindowsMediaControls, MediaControlsByDefault);
}

void SettingsViewModel::setMediaControls(bool enabled)
{
    if (mediaControls() == enabled && m_settings.contains(keys::WindowsMediaControls)) {
        return;
    }
    m_settings.setBoolean(keys::WindowsMediaControls, enabled);
}

int SettingsViewModel::closeBehavior() const
{
    // Earlier versions closed to the tray only on 0 and quit on any other
    // number, so every other number reads as Quit.
    return m_settings.integer(keys::CloseBehavior, CloseToTray) == CloseToTray ? CloseToTray : CloseQuits;
}

void SettingsViewModel::setCloseBehavior(int behavior)
{
    if (behavior != CloseToTray && behavior != CloseQuits) {
        return;
    }
    if (m_settings.contains(keys::CloseBehavior) && m_settings.integer(keys::CloseBehavior, CloseToTray) == behavior) {
        return;
    }
    m_settings.setInteger(keys::CloseBehavior, behavior);
}

QStringList SettingsViewModel::closeChoices() const
{
    return {tr("Minimize to tray"), tr("Quit")};
}

QString SettingsViewModel::displayName() const
{
    return trimmedName(m_settings.string(keys::UserDisplayName));
}

bool SettingsViewModel::displayNameShown() const
{
    return !m_mode.accountSelected();
}

QString SettingsViewModel::trackView() const
{
    // Grid is the default; only "list" chooses the table.
    return m_settings.string(keys::TrackView) == QLatin1StringView("list") ? QStringLiteral("list")
                                                                           : QStringLiteral("grid");
}

void SettingsViewModel::setTrackView(const QString& view)
{
    const QString stored = view == QLatin1StringView("list") ? QStringLiteral("list") : QStringLiteral("grid");
    if (m_settings.contains(keys::TrackView) && trackView() == stored) {
        return;
    }
    m_settings.setString(keys::TrackView, stored);
}

bool SettingsViewModel::isDisplayNameEdit(const QString& text) const
{
    return trimmedName(text) != displayName();
}

QString SettingsViewModel::saveDisplayName(const QString& text)
{
    const QString trimmed = trimmedName(text);
    m_settings.setString(keys::UserDisplayName, trimmed);
    return trimmed;
}

void SettingsViewModel::resetDefaults()
{
    core::resetPreferencesToDefaults(m_settings);
    // The player keeps its own copy of autoplay.
    m_player.setAutoplay(m_settings.boolean(keys::Autoplay, true));
}

QString SettingsViewModel::trimmedName(const QString& text)
{
    return core::account::trimProfileName(text);
}

} // namespace lmp::ui
