#include "core/mode/ModeService.h"

#include "core/account/AccountServer.h"
#include "core/account/AccountSessionService.h"
#include "core/db/AccountRepository.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

#include <QLoggingCategory>

#include <optional>

namespace lmp::core::mode {

namespace {

Q_LOGGING_CATEGORY(lcMode, "lmp.mode")

namespace keys = settings::keys;
using account::AccountSessionState;

} // namespace

ModeService::ModeService(const Dependencies& dependencies, QObject* parent)
    : QObject(parent)
    , m_settings(dependencies.settings)
    , m_session(dependencies.session)
    , m_accounts(dependencies.accounts)
    , m_addonsOffered(dependencies.addonsOffered)
{
    connect(&m_session, &account::AccountSessionService::stateChanged, this, &ModeService::onSessionStateChanged);
    connect(&m_session, &account::AccountSessionService::ownerChanged, this, &ModeService::onOwnerChanged);
}

void ModeService::start()
{
    m_mode = resolveStoredMode();
    applyDatabaseContext();
    emit changed();
}

SourceMode ModeService::resolveStoredMode()
{
    const QString stored = m_settings.string(keys::RemoteAccessMode);
    const bool usedApiKey = stored == RetiredApiKeyModeName;
    if (!stored.isEmpty() && !usedApiKey) {
        return sourceModeFromStored(stored);
    }
    const SourceMode initial = usedApiKey && m_addonsOffered ? SourceMode::Addons : SourceMode::LocalOnly;
    m_settings.setString(keys::RemoteAccessMode, QString(sourceModeName(initial)));
    return initial;
}

ModeConditions ModeService::conditions() const
{
    return ModeConditions{m_session.isAvailable(), m_session.state()};
}

bool ModeService::isAvailable(SourceMode mode) const
{
    return isSourceModeAvailable(mode, conditions());
}

bool ModeService::hasRemoteAccess() const
{
    return m_mode != SourceMode::LocalOnly && isAvailable(m_mode);
}

bool ModeService::setMode(SourceMode mode)
{
    if (!isAvailable(mode)) {
        return false;
    }
    if (!commitMode(mode) && mode == SourceMode::Account) {
        // Without its library context Account mode would show another
        // owner's (or no) data, so it is not kept.
        turnOffSource();
        return false;
    }
    return true;
}

SourceMode ModeService::sourceWithout(SourceMode gone) const
{
    if (!addonsOffered()) {
        return SourceMode::LocalOnly;
    }
    return gone != SourceMode::Account && isAvailable(SourceMode::Account) ? SourceMode::Account
                                                                          : SourceMode::Addons;
}

void ModeService::turnOffSource()
{
    const SourceMode next = sourceWithout(m_mode);
    if (!commitMode(next) && next == SourceMode::Account) {
        commitMode(SourceMode::LocalOnly);
    }
}

bool ModeService::melometaEnabled() const
{
    return m_settings.boolean(keys::MelometaEnabled, true);
}

void ModeService::setMelometaEnabled(bool enabled)
{
    if (enabled == melometaEnabled()) {
        return;
    }
    m_settings.setBoolean(keys::MelometaEnabled, enabled);
    // Answers asked for before the switch must not land.
    ++m_generation;
    emit changed();
}

bool ModeService::radiometaEnabled() const
{
    return m_settings.boolean(keys::RadiometaEnabled, true);
}

void ModeService::setRadiometaEnabled(bool enabled)
{
    if (enabled != radiometaEnabled()) {
        m_settings.setBoolean(keys::RadiometaEnabled, enabled);
        emit changed();
    }
}

bool ModeService::otherStationsOffered() const
{
    if (m_mode == SourceMode::Account) {
        return m_accountServerFeatures && m_accountServerFeatures->contains(account::features::Stations);
    }
    return playbackAddonOffers(addon::AddonAbility::Stations);
}

void ModeService::setPlaybackAddonReady(bool ready, addon::AddonAbilities abilities)
{
    if (ready == m_playbackAddonReady && abilities == m_addonAbilities) {
        return;
    }
    m_playbackAddonReady = ready;
    m_addonAbilities = abilities;
    emit changed();
}

bool ModeService::commitMode(SourceMode mode)
{
    m_mode = mode;
    m_settings.setString(keys::RemoteAccessMode, QString(sourceModeName(mode)));
    ++m_generation;
    const bool contextApplied = applyDatabaseContext();
    emit changed();
    return contextApplied;
}

bool ModeService::applyDatabaseContext()
{
    Result<void> applied = Result<void>::success();
    if (m_mode == SourceMode::Account) {
        // Until the session names its owner (it has none while signed out),
        // Account mode reads the local context, as at every start.
        const QString owner = m_session.profile().id;
        applied = owner.isEmpty() ? m_accounts.setRemoteLibraryContext(QString(LocalOnlyModeName))
                                  : m_accounts.setRemoteLibraryContext(QString(AccountModeName), owner);
    } else {
        applied = m_accounts.setRemoteLibraryContext(QString(sourceModeName(m_mode)));
    }
    if (!applied) {
        qCWarning(lcMode) << "Could not set the active library context:" << applied.failure().detail;
        return false;
    }
    return true;
}

void ModeService::setConnectivity(Connectivity connectivity)
{
    if (connectivity.online == m_connectivity.online && connectivity.metered == m_connectivity.metered) {
        return;
    }
    m_connectivity = connectivity;
    emit changed();
}

void ModeService::setAccountServerFeatures(const std::optional<QStringList>& features)
{
    if (m_accountServerFeatures == features) {
        return;
    }
    m_accountServerFeatures = features;
    // Requests made for the other server's features must not land.
    ++m_generation;
    emit changed();
}

Capabilities ModeService::capabilities() const
{
    return Capabilities::compute(CapabilityInputs{.mode = m_mode,
                                                  .conditions = conditions(),
                                                  .accountServerFeatures = m_accountServerFeatures,
                                                  .connectivity = m_connectivity,
                                                  .melometaEnabled = melometaEnabled(),
                                                  .radiometaEnabled = radiometaEnabled(),
                                                  .playbackAddonReady = m_playbackAddonReady,
                                                  .addonAbilities = m_addonAbilities});
}

bool ModeService::isCurrent(const RemoteScope& scope) const
{
    return scope.generation == m_generation && scope.mode == m_mode;
}

void ModeService::onSessionStateChanged()
{
    if (m_mode != SourceMode::Account) {
        // Only the availability of Account mode changed.
        emit changed();
        return;
    }
    if (m_session.state() == AccountSessionState::SignedOut) {
        // Signed out, rejected or a failed restore: Account mode has no
        // session left to serve it.
        turnOffSource();
        return;
    }
    // Requests made for the previous session state must not land.
    ++m_generation;
    emit changed();
}

void ModeService::onOwnerChanged(const QString& ownerId)
{
    ++m_generation;
    if (m_mode == SourceMode::Account && ownerId.isEmpty()) {
        turnOffSource();
        return;
    }
    applyDatabaseContext();
    emit changed();
}

} // namespace lmp::core::mode
