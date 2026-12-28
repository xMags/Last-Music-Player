#include "ui/addons/AddonsViewModel.h"

#include "core/addon/AddonStatusCheck.h"
#include "core/mode/ModeService.h"

#include <algorithm>

namespace lmp::ui {

using core::mode::SourceMode;

AddonsViewModel::AddonsViewModel(const Parts& parts, QObject* parent)
    : QObject(parent)
    , m_mode(parts.mode)
    , m_addons(parts.addons)
    , m_status(parts.status)
    , m_adding(parts.mode, parts.addons)
{
    showCards();
    connect(&m_addons, &core::addon::AddonList::changed, this, &AddonsViewModel::showCards);
    connect(&m_status, &core::addon::AddonStatusCheck::changed, this, &AddonsViewModel::showCards);
    connect(&m_mode, &core::mode::ModeService::changed, this, &AddonsViewModel::followMode);
}

bool AddonsViewModel::melometaOn() const
{
    return m_mode.melometaInUse();
}

bool AddonsViewModel::radiometaOn() const
{
    return m_mode.radiometaInUse();
}

bool AddonsViewModel::paused() const
{
    return m_mode.mode() != SourceMode::Addons;
}

bool AddonsViewModel::radiometaPaused() const
{
    return !m_mode.radiometaOffered();
}

QString AddonsViewModel::pausedTitle() const
{
    switch (m_mode.mode()) {
    case SourceMode::LocalOnly:
        return tr("Paused while Offline is in use");
    case SourceMode::Account:
        return tr("Paused while you're signed in");
    case SourceMode::Addons:
        break;
    }
    return {};
}

QString AddonsViewModel::pausedText() const
{
    switch (m_mode.mode()) {
    case SourceMode::LocalOnly:
        return tr("Only the music on this PC plays. Addons come back when you turn Offline off in Settings.");
    case SourceMode::Account:
        return radiometaPaused()
            ? tr("Your account finds and plays the music. Addons come back when you sign out.")
            : tr("Your account finds and plays the music. Only Radiometa works beside it, for live radio. "
                 "The other addons come back when you sign out.");
    case SourceMode::Addons:
        break;
    }
    return {};
}

void AddonsViewModel::openPage()
{
    m_pageOpen = true;
    m_status.setActive(!paused());
}

void AddonsViewModel::closePage()
{
    m_pageOpen = false;
    m_status.setActive(false);
}

void AddonsViewModel::setMelometaOn(bool on)
{
    if (!paused()) {
        m_mode.setMelometaEnabled(on);
    }
}

void AddonsViewModel::setRadiometaOn(bool on)
{
    if (!radiometaPaused()) {
        m_mode.setRadiometaEnabled(on);
    }
}

void AddonsViewModel::removePlaybackAddon(const QString& id)
{
    if (!m_addons.remove(id)) {
        emit removeFailed(tr("The addon could not be removed. Try again."));
    }
}

void AddonsViewModel::movePlaybackAddonUp(const QString& id)
{
    m_addons.moveUp(id);
}

void AddonsViewModel::movePlaybackAddonDown(const QString& id)
{
    m_addons.moveDown(id);
}

void AddonsViewModel::setPlaybackAddonOn(const QString& id, bool on)
{
    if (!paused()) {
        m_addons.setEnabled(id, on);
    }
}

void AddonsViewModel::retryPlaybackAddon(const QString& id)
{
    m_status.askAgain(id);
}

void AddonsViewModel::followMode()
{
    m_status.setActive(m_pageOpen && !paused());
    showCards();
    emit changed();
}

void AddonsViewModel::showCards()
{
    const QList<core::addon::PlaybackAddon>& addons = m_addons.addons();
    const auto findsSongs = [](const core::addon::PlaybackAddon& addon) {
        return addon.abilities.testFlag(core::addon::AddonAbility::Match);
    };
    const auto first = std::find_if(addons.cbegin(), addons.cend(), findsSongs);
    const bool haveAnOrder = std::count_if(addons.cbegin(), addons.cend(), findsSongs) > 1;

    QList<PlaybackAddonModel::Card> cards;
    for (auto addon = addons.cbegin(); addon != addons.cend(); ++addon) {
        cards.append({*addon, statusOf(*addon), haveAnOrder && addon == first});
    }
    m_playbackAddons.show(cards);
}

PlaybackAddonModel::Status AddonsViewModel::statusOf(const core::addon::PlaybackAddon& addon) const
{
    using Status = PlaybackAddonModel::Status;
    if (paused() || !addon.enabled) {
        return Status::Off;
    }
    switch (m_status.status(addon.id)) {
    case core::addon::AddonStatus::Unknown:
        break;
    case core::addon::AddonStatus::Checking:
        return Status::Checking;
    case core::addon::AddonStatus::Ready:
        return Status::Ready;
    case core::addon::AddonStatus::Unreachable:
        return Status::Unreachable;
    case core::addon::AddonStatus::WrongKey:
        return Status::WrongKey;
    }
    return Status::Unknown;
}

} // namespace lmp::ui
