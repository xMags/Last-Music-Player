#include "ui/addons/AddAddonViewModel.h"

#include "ui/addons/AddonAbilityTexts.h"

#include "core/mode/ModeService.h"
#include "ui/addons/PlaybackAddonModel.h"

#include <algorithm>
#include <optional>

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

QStringList AddAddonViewModel::addonAbilities() const
{
    return addonAbilitySentences(m_addon.abilities);
}

QUrl AddAddonViewModel::addonLogo() const
{
    return PlaybackAddonModel::shownLogo(m_addon.logoUrl);
}

QString AddAddonViewModel::readyText() const
{
    return m_addon.abilities.testFlag(core::addon::AddonAbility::Match) ? tr("Press play on any song.")
                                                                         : addonAbilities().join(QLatin1Char('\n'));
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
    m_addon = {addon->name, addon->baseUrl, addon->abilities, addon->logoUrl, true};
    reset(Step::Key);
}

void AddAddonViewModel::lookUp(const QString& addressOrLink)
{
    if (m_busy) {
        return;
    }
    beginAsking();
    if (const std::optional<core::addon::AddonLink> link = core::addon::addonLink(addressOrLink)) {
        addFromLink(*link);
        return;
    }
    lookUpAddress(addressOrLink);
}

void AddAddonViewModel::lookUpAddress(const QString& address)
{
    m_addons.lookUp(address).then(this, [this](const core::addon::AddonLookup& lookup) {
        if (lookup.problem) {
            fail(*lookup.problem);
            return;
        }
        m_addon = lookup.addon;
        reset(Step::Key);
    });
}

void AddAddonViewModel::addFromLink(const core::addon::AddonLink& link)
{
    if (link.key.isEmpty()) {
        lookUpAddress(link.addressWithoutKey);
        return;
    }
    m_addons.lookUp(link.addressWithoutKey).then(this, [this, link](const core::addon::AddonLookup& lookup) {
        if (!lookup.problem && !lookup.addon.needsKey) {
            addFound(lookup.addon, {});
            return;
        }
        const bool noUseAskingAgain =
            lookup.problem == AddOutcome::Cancelled || lookup.problem == AddOutcome::Unreachable;
        if (noUseAskingAgain) {
            fail(*lookup.problem);
            return;
        }
        // Nothing answers there, so the last part is a key.
        addFromLinkWithKey(link);
    });
}

void AddAddonViewModel::addFromLinkWithKey(const core::addon::AddonLink& link)
{
    m_addons.lookUp(link.address).then(this, [this, key = link.key](const core::addon::AddonLookup& lookup) {
        if (lookup.problem) {
            fail(*lookup.problem);
            return;
        }
        addFound(lookup.addon, key);
    });
}

void AddAddonViewModel::addFound(const core::addon::FoundAddon& addon, const QString& key)
{
    m_addon = addon;
    m_addons.add(addon, key).then(this, [this](AddOutcome outcome) { finishLink(outcome); });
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

void AddAddonViewModel::finishLink(AddOutcome outcome)
{
    if (outcome == AddOutcome::Added) {
        reset(Step::Done);
        return;
    }
    if (outcome == AddOutcome::Cancelled) {
        return;
    }
    // Still at the first step, which knows no addon yet.
    m_addon = {};
    if (outcome == AddOutcome::WrongKey) {
        showError(tr("The addon didn't accept this link. Ask for a new one."));
        return;
    }
    fail(outcome);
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
    showError(failureText(outcome));
}

void AddAddonViewModel::showError(const QString& text)
{
    m_busy = false;
    m_error = text;
    emit changed();
}

QString AddAddonViewModel::failureText(AddOutcome outcome)
{
    switch (outcome) {
    case AddOutcome::Added:
    case AddOutcome::Cancelled:
        break;
    case AddOutcome::InvalidAddress:
        return tr("Enter the addon's link or address. Outside your home network it must start with https://.");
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
