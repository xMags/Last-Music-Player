#include "core/account/AccountServerChoice.h"

#include "core/account/AccountClient.h"
#include "core/account/AccountSessionService.h"
#include "core/mode/ModeService.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

namespace lmp::core::account {

AccountServerChoice::AccountServerChoice(const Dependencies& dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(dependencies)
{
}

void AccountServerChoice::start()
{
    const QString stored = m_deps.settings.string(settings::keys::AccountServer);
    if (stored.isEmpty()) {
        apply(std::nullopt);
        return;
    }
    std::optional<AccountServer> server = deserializeAccountServer(stored);
    if (!server) {
        m_deps.settings.remove(settings::keys::AccountServer);
    }
    apply(server);
    if (server) {
        refresh();
    }
}

void AccountServerChoice::refresh()
{
    const std::optional<AccountServer>& current = m_deps.client.server();
    if (!current) {
        return;
    }
    const AccountServerAddress address{.origin = current->origin, .path = current->path, .kind = current->kind};
    const QString asked = current->address();
    // `this` as the context: the answer is dropped if this object is gone.
    m_deps.client.describeServer(address).then(this, [this, asked](const Result<AccountServer>& answer) {
        const std::optional<AccountServer>& now = m_deps.client.server();
        if (!answer || !now || now->address() != asked || answer.value().address() != asked || answer.value() == *now) {
            return;
        }
        if (!m_deps.settings.trySetString(settings::keys::AccountServer, serializeAccountServer(answer.value()))) {
            return;
        }
        apply(answer.value());
    });
}

const std::optional<AccountServer>& AccountServerChoice::server() const
{
    return m_deps.client.server();
}

QFuture<Result<AccountServer>> AccountServerChoice::describe(const QString& typedAddress,
                                                                AccountServerKind kind)
{
    std::optional<AccountServerAddress> address = accountServerAddressFromTyped(typedAddress);
    if (!address) {
        return QtFuture::makeReadyValueFuture(
            Result<AccountServer>(Failure::of(FailureKind::InvalidResponse, QStringLiteral("address"))));
    }
    address->kind = kind;
    return m_deps.client.describeServer(*address);
}

bool AccountServerChoice::choose(const std::optional<AccountServer>& server)
{
    if (m_deps.session.state() != AccountSessionState::SignedOut) {
        return false;
    }
    if (server == m_deps.client.server()) {
        return true;
    }
    bool saved = false;
    if (server) {
        saved = m_deps.settings.trySetString(settings::keys::AccountServer, serializeAccountServer(*server));
    } else {
        // remove() is false when there was nothing to remove, which is fine.
        saved = m_deps.settings.remove(settings::keys::AccountServer)
            || !m_deps.settings.contains(settings::keys::AccountServer);
    }
    if (!saved) {
        return false;
    }
    apply(server);
    return true;
}

void AccountServerChoice::apply(const std::optional<AccountServer>& server)
{
    m_deps.client.setServer(server);
    m_deps.mode.setAccountServerFeatures(server ? std::optional<QStringList>(server->features) : std::nullopt);
    emit changed();
}

} // namespace lmp::core::account
