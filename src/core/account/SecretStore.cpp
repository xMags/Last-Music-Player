#include "core/account/SecretStore.h"

namespace lmp::core::account {

namespace {

[[nodiscard]] QString addonKeyTarget(const QString& addonId)
{
    return QStringLiteral("LastMusicPlayer/PlaybackAddon/%1/v1").arg(addonId);
}

} // namespace

SecretStore::SecretStore(platform::ICredentialStore& credentials)
    : m_credentials(credentials)
{
}

Result<std::optional<QString>> SecretStore::readAccountSession()
{
    return m_credentials.read(AccountSessionTarget);
}

Result<void> SecretStore::writeAccountSession(const QString& session)
{
    return m_credentials.write(AccountSessionTarget, session);
}

Result<void> SecretStore::removeAccountSession()
{
    return m_credentials.remove(AccountSessionTarget);
}

Result<platform::CredentialRemoval> SecretStore::removeAccountSessionIfMatches(const QString& expected)
{
    // An empty expectation never names a real session; checked here as well
    // so no store implementation can get it wrong.
    if (expected.isEmpty()) {
        return platform::CredentialRemoval::Mismatch;
    }
    return m_credentials.removeIfMatches(AccountSessionTarget, expected);
}

Result<std::optional<QString>> SecretStore::readAddonKey(const QString& addonId)
{
    return m_credentials.read(addonKeyTarget(addonId));
}

Result<void> SecretStore::writeAddonKey(const QString& addonId, const QString& key)
{
    return m_credentials.write(addonKeyTarget(addonId), key);
}

Result<void> SecretStore::removeAddonKey(const QString& addonId)
{
    return m_credentials.remove(addonKeyTarget(addonId));
}

Result<void> SecretStore::removeRetiredApiKey()
{
    return m_credentials.remove(RetiredApiKeyTarget);
}

} // namespace lmp::core::account
