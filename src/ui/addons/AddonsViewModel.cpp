#include "ui/addons/AddonsViewModel.h"

#include "core/mode/ModeService.h"

namespace lmp::ui {

using core::mode::SourceMode;

AddonsViewModel::AddonsViewModel(core::mode::ModeService& mode, core::addon::AddonList& addons, QObject* parent)
    : QObject(parent)
    , m_mode(mode)
    , m_addons(addons)
{
    m_playbackAddons.show(m_addons.addons());
    connect(&m_addons, &core::addon::AddonList::changed, this,
            [this]() { m_playbackAddons.show(m_addons.addons()); });
    connect(&m_mode, &core::mode::ModeService::changed, this, &AddonsViewModel::changed);
}

bool AddonsViewModel::melometaOn() const
{
    return m_mode.capabilities().discoverMusic;
}

bool AddonsViewModel::paused() const
{
    return m_mode.mode() != SourceMode::Addons;
}

QString AddonsViewModel::pausedText() const
{
    switch (m_mode.mode()) {
    case SourceMode::LocalOnly:
        return tr("Paused while Offline is in use");
    case SourceMode::Account:
        return tr("Paused while your account is in use");
    case SourceMode::ApiKey:
        return tr("Paused while your API key is in use");
    case SourceMode::Addons:
        break;
    }
    return {};
}

void AddonsViewModel::setMelometaOn(bool on)
{
    if (!paused()) {
        m_mode.setMelometaEnabled(on);
    }
}

void AddonsViewModel::addPlaybackAddon(const QString& address, const QString& key)
{
    m_addons.add(address, key).then(this, [this](core::addon::AddOutcome outcome) {
        if (outcome == core::addon::AddOutcome::Added) {
            emit playbackAddonAdded();
        } else {
            emit addFailed(failureText(outcome));
        }
    });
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

void AddonsViewModel::setPlaybackAddonOn(const QString& id, bool on)
{
    if (!paused()) {
        m_addons.setEnabled(id, on);
    }
}

QString AddonsViewModel::failureText(core::addon::AddOutcome outcome)
{
    using core::addon::AddOutcome;
    switch (outcome) {
    case AddOutcome::Added:
        break;
    case AddOutcome::InvalidAddress:
        return tr("Enter the addon's address. Outside your home network it must start with https://.");
    case AddOutcome::MissingKey:
        return tr("Enter the addon's key.");
    case AddOutcome::Unreachable:
        return tr("The addon didn't answer. Check that it is running and try again.");
    case AddOutcome::NotAnAddon:
        return tr("There is no addon at this address.");
    case AddOutcome::Unsupported:
        return tr("This addon doesn't work with this version of the app.");
    case AddOutcome::WrongKey:
        return tr("The addon didn't accept this key.");
    case AddOutcome::Busy:
        return tr("Your data is being cleaned up. Try again in a moment.");
    case AddOutcome::StorageFailed:
        return tr("The addon could not be saved. Try again.");
    }
    return {};
}

} // namespace lmp::ui
