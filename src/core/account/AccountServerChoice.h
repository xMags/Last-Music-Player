#pragma once

#include "core/account/AccountServer.h"
#include "core/async/Result.h"

#include <QFuture>
#include <QObject>
#include <QString>

#include <optional>

namespace lmp::core {
class SettingsStore;
}

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::core::account {

class AccountClient;
class AccountSessionService;

// Which account server the app signs in to: the service built into the app,
// or a compatible server the user chose by address. The choice is kept in
// the settings file and applied at start, before the stored session is
// restored, so a session is always checked with the server that issued it.
// It changes only while signed out.
//
// Applying a server points the account client at it and tells the mode
// service which optional features it offers.
//
// Threading: lives on the GUI thread and is used only there.
class AccountServerChoice final : public QObject {
    Q_OBJECT

public:
    struct Dependencies {
        AccountClient& client;
        AccountSessionService& session;
        mode::ModeService& mode;
        SettingsStore& settings;
    };

    // Every dependency must outlive this object.
    explicit AccountServerChoice(const Dependencies& dependencies, QObject* parent = nullptr);

    // Reads and applies the stored choice. A stored value that is no longer
    // valid is removed and the built-in service is used. A stored server is
    // then asked again what it offers (refresh()).
    void start();

    // Asks the chosen server again what it offers and, when that changed,
    // keeps and applies the new description, signed in or not: the origin
    // stays the same, so the session does too. Nothing changes when the
    // server can't be reached, or when another server was chosen meanwhile.
    void refresh();

    // The chosen server; nothing for the built-in service.
    [[nodiscard]] const std::optional<AccountServer>& server() const;

    // Asks the server of this kind at a typed address what it offers
    // (AccountClient::describeServer), without choosing it. InvalidResponse
    // with the detail "address" when the address cannot be used.
    [[nodiscard]] QFuture<Result<AccountServer>> describe(const QString& typedAddress,
                                                          AccountServerKind kind = AccountServerKind::Compatible);

    // Chooses a described server, or with nothing the built-in service. False
    // (and nothing changes) unless signed out, or when the choice could not
    // be saved.
    [[nodiscard]] bool choose(const std::optional<AccountServer>& server);

signals:
    void changed();

private:
    void apply(const std::optional<AccountServer>& server);

    Dependencies m_deps;
};

} // namespace lmp::core::account
