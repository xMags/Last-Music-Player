#pragma once

#include "core/async/Result.h"
#include "platform/ICredentialStore.h"

#include <QLatin1StringView>
#include <QString>

#include <optional>

namespace lmp::core::account {

// The application's secrets, kept in the system credential store: the account
// session (the bearer token of the signed-in account) and the key of each
// playback addon. The target names are shared with installed earlier versions
// and must never change.
//
// Thread-safe, as the credential store is.
class SecretStore {
public:
    static constexpr QLatin1StringView AccountSessionTarget{"LastMusicPlayer/AccountSession/v1"};
    // Where earlier versions kept the API key of a music server; only removed.
    static constexpr QLatin1StringView RetiredApiKeyTarget{"LastMusicPlayer/ProviderApiKey/v1"};

    // The credential store must outlive this object.
    explicit SecretStore(platform::ICredentialStore& credentials);

    [[nodiscard]] Result<std::optional<QString>> readAccountSession();
    [[nodiscard]] Result<void> writeAccountSession(const QString& session);
    [[nodiscard]] Result<void> removeAccountSession();
    // Signing out removes the session only when it is still the one being
    // signed out, so a newer sign-in that replaced it in the meantime stays.
    [[nodiscard]] Result<platform::CredentialRemoval> removeAccountSessionIfMatches(const QString& expected);

    // One key per addon, by the id the addon list gave it.
    [[nodiscard]] Result<std::optional<QString>> readAddonKey(const QString& addonId);
    [[nodiscard]] Result<void> writeAddonKey(const QString& addonId, const QString& key);
    [[nodiscard]] Result<void> removeAddonKey(const QString& addonId);

    [[nodiscard]] Result<void> removeRetiredApiKey();

private:
    platform::ICredentialStore& m_credentials;
};

} // namespace lmp::core::account
