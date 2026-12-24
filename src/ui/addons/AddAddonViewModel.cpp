#include "ui/addons/AddAddonViewModel.h"

#include "core/mode/ModeService.h"
#include "ui/addons/PlaybackAddonModel.h"

#include <algorithm>

namespace lmp::ui {

using core::addon::AddOutcome;
using core::addon::KeyCheck;

AddAddonViewModel::AddAddonViewModel(core::mode::ModeService& mode, core::addon::AddonList& addons, QObject* parent)
    : QObject(parent)
    , m_mode(mode)
    , m_addons(addons)
{
}

QString AddAddonViewModel::addonAddress() const
{
    return PlaybackAddonModel::shownAddress(m_addon.baseUrl);
}

void AddAddonViewModel::start()
{
    m_changedAddonId.clear();
    m_addon = {};
    reset(Step::Address);
}

void AddAddonViewModel::startKeyChange(const QString& addonId)
{
    const QList<core::addon::PlaybackAddon>& addons = m_addons.addons();
    const auto addon = std::find_if(addons.cbegin(), addons.cend(),
                                    [&addonId](const core::addon::PlaybackAddon& known) { return known.id == addonId; });
    if (addon == addons.cend()) {
        return;
    }
    m_changedAddonId = addonId;
    m_addon = {addon->name, addon->baseUrl, addon->offersHome};
    reset(Step::Key);
}

void AddAddonViewModel::lookUp(const QString& address)
{
    if (m_busy) {
        return;
    }
    beginAsking();
    m_addons.lookUp(address).then(this, [this](const core::addon::AddonLookup& lookup) {
        if (lookup.problem) {
            fail(*lookup.problem);
            return;
        }
        m_addon = lookup.addon;
        reset(Step::Key);
    });
}

void AddAddonViewModel::submitKey(const QString& key)
{
    if (m_busy) {
        return;
    }
    beginAsking();
    if (!changesKey()) {
        m_addons.add(m_addon, key).then(this, [this](AddOutcome outcome) { finishAdding(outcome); });
        return;
    }
    // Offline sends nothing: the key is checked when the addons are back.
    const KeyCheck check = m_mode.mode() == core::mode::SourceMode::LocalOnly ? KeyCheck::Skip : KeyCheck::Ask;
    m_addons.changeKey(m_changedAddonId, key, check).then(this, [this](AddOutcome outcome) {
        finishKeyChange(outcome);
    });
}

void AddAddonViewModel::back()
{
    m_addons.cancelAdding();
    reset(Step::Address);
}

void AddAddonViewModel::clearError()
{
    if (m_error.isEmpty()) {
        return;
    }
    m_error.clear();
    emit changed();
}

void AddAddonViewModel::cancel()
{
    m_addons.cancelAdding();
    m_busy = false;
    emit changed();
}

void AddAddonViewModel::reset(Step step)
{
    m_step = step;
    m_busy = false;
    m_error.clear();
    emit changed();
}

void AddAddonViewModel::beginAsking()
{
    m_busy = true;
    m_error.clear();
    emit changed();
}

void AddAddonViewModel::finishAdding(AddOutcome outcome)
{
    if (outcome != AddOutcome::Added) {
        fail(outcome);
        return;
    }
    reset(Step::Done);
}

void AddAddonViewModel::finishKeyChange(AddOutcome outcome)
{
    if (outcome != AddOutcome::Added) {
        fail(outcome);
        return;
    }
    reset(Step::Key);
    emit keyChanged();
}

void AddAddonViewModel::fail(AddOutcome outcome)
{
    // Whatever cancelled it has set the step already.
    if (outcome == AddOutcome::Cancelled) {
        return;
    }
    m_busy = false;
    m_error = failureText(outcome);
    emit changed();
}

QString AddAddonViewModel::failureText(AddOutcome outcome)
{
    switch (outcome) {
    case AddOutcome::Added:
    case AddOutcome::Cancelled:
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
