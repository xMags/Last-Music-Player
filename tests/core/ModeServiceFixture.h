#pragma once

#include <QFuture>
#include <QString>
#include <QTest>

#include <optional>

#include "AccountSessionFixture.h"
#include "FakeHttpTransport.h"
#include "TempLibrary.h"
#include "core/account/AccountSessionState.h"
#include "core/addon/AddonClient.h"
#include "core/addon/AddonList.h"
#include "core/db/AccountRepository.h"
#include "core/mode/ModeService.h"
#include "core/settings/SettingKeys.h"

namespace lmp::test {

// A mode service over the account session fixture (fake network and
// credentials, real settings file) and a real library database in a temporary
// folder.
class ModeServiceFixture {
public:
    explicit ModeServiceFixture(bool addonsOffered = false)
        : accounts(library.database())
        , modes({session.settings, session.service, accounts, addonsOffered})
        , addonClient(session.transport)
        , addons({session.settings, session.secrets, addonClient, session.gate})
    {
    }

    [[nodiscard]] QString storedMode() const
    {
        return session.settings.string(core::settings::keys::RemoteAccessMode, QStringLiteral("<none>"));
    }

    [[nodiscard]] QString contextMode()
    {
        return library.text("SELECT RemoteMode FROM ActiveAccountContext WHERE SingletonId=1;");
    }

    [[nodiscard]] QString contextAccount()
    {
        return library.text("SELECT AccountId FROM ActiveAccountContext WHERE SingletonId=1;");
    }

    // Restores a stored session the service confirms.
    [[nodiscard]] bool validate(const QString& owner)
    {
        session.storeSession(QStringLiteral("bearer-") + owner);
        session.transport.script(kProfilePath, AccountSessionFixture::profileAnswer(owner));
        session.service.restore();
        return QTest::qWaitFor(
            [this, owner]() {
                return session.service.state() == core::account::AccountSessionState::Validated
                    && session.service.profile().id == owner;
            },
            3000);
    }

    // Restores a stored session the service cannot be asked about.
    [[nodiscard]] bool restoreOffline(const QString& owner)
    {
        session.storeSession(QStringLiteral("bearer-") + owner);
        session.setHints(owner);
        session.transport.script(kProfilePath, FakeHttpTransport::failed(core::FailureKind::Network));
        session.service.restore();
        return waitForSession(core::account::AccountSessionState::Offline);
    }

    [[nodiscard]] bool waitForSession(core::account::AccountSessionState state) const
    {
        return QTest::qWaitFor([this, state]() { return session.service.state() == state; }, 3000);
    }

    // The outcome once the future finished, or nothing after 3 s.
    template <typename T>
    [[nodiscard]] static std::optional<T> outcomeOf(QFuture<T> future)
    {
        if (!QTest::qWaitFor([&future]() { return future.isFinished(); }, 3000) || future.resultCount() != 1) {
            return std::nullopt;
        }
        return future.result();
    }

    AccountSessionFixture session;
    TempLibrary library;
    core::db::AccountRepository accounts;
    core::mode::ModeService modes;
    core::addon::AddonClient addonClient;
    core::addon::AddonList addons;
};

} // namespace lmp::test
