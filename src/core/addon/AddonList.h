#pragma once

#include "core/addon/AddonClient.h"
#include "core/async/RequestScope.h"

#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>

#include <functional>
#include <optional>

namespace lmp::core {
class SettingsStore;
class UserDataOperationGate;
}

namespace lmp::core::account {
class SecretStore;
}

namespace lmp::core::addon {

// An addon the user added.
struct PlaybackAddon {
    // Made here when it is added; names its key in the credential store.
    QString id;
    QString name;
    QString baseUrl;
    bool enabled = true;
    // What it offers, as it last said.
    AddonAbilities abilities;
    // The logo its manifest names; empty when it has none.
    QString logoUrl;
    // False for one that anybody may use; it is asked without a key.
    bool needsKey = true;

    friend bool operator==(const PlaybackAddon&, const PlaybackAddon&) = default;
};

enum class AddOutcome {
    Added,
    // Empty, not an address, or plain http outside the home network.
    InvalidAddress,
    MissingKey,
    Unreachable,
    // Something else answers at the address.
    NotAnAddon,
    // An addon, but one that offers nothing or speaks another version.
    Unsupported,
    WrongKey,
    // User data is being cleaned up; nothing was stored.
    Busy,
    StorageFailed,
    // cancelAdding() was called, or something newer was asked for.
    Cancelled,
};

// An addon that answers at an address and works with this app.
struct FoundAddon {
    // The address's host when the addon doesn't say its name.
    QString name;
    QString baseUrl;
    AddonAbilities abilities;
    QString logoUrl;
    bool needsKey = true;
};

struct AddonLookup {
    FoundAddon addon;
    // Why there is no addon to add; nothing when it was found.
    std::optional<AddOutcome> problem;
};

enum class KeyCheck {
    // The addon is asked whether it takes the key.
    Ask,
    // Nothing is sent.
    Skip,
};

// The addons the user added, in the order they are asked. Kept in
// the settings file, their keys in the credential store.
//
// Adding one takes two steps: lookUp() finds out what answers at an address,
// add() then sends it the key and keeps it. One of these (or changeKey) runs
// at a time: a newer one, or cancelAdding(), ends the one before it, whose
// late answer then changes nothing.
//
// GUI thread only.
class AddonList final : public QObject {
    Q_OBJECT

public:
    struct Dependencies {
        SettingsStore& settings;
        account::SecretStore& secrets;
        AddonClient& client;
        UserDataOperationGate& gate;
    };

    // Reads the list. Every dependency must outlive this object.
    explicit AddonList(Dependencies dependencies, QObject* parent = nullptr);

    [[nodiscard]] const QList<PlaybackAddon>& addons() const { return m_addons; }
    // Those switched on whose key can be read or that need none, in order.
    [[nodiscard]] QList<AddonConnection> connections() const;
    // Those of them that have all of these abilities.
    [[nodiscard]] QList<AddonConnection> connections(AddonAbilities needed) const;
    // Nothing for one that is not in the list.
    [[nodiscard]] AddonAbilities abilitiesOf(const QString& id) const;
    // Everything those switched on offer together.
    [[nodiscard]] AddonAbilities abilities() const;

    // Asks the address what it is; sends no key.
    [[nodiscard]] QFuture<AddonLookup> lookUp(const QString& address);
    // Asks the addon whether it takes the key, unless it needs none, then
    // keeps it, last in the order. An address already in the list keeps its
    // place and gets the new key.
    [[nodiscard]] QFuture<AddOutcome> add(const FoundAddon& addon, const QString& key);
    // Both steps at once.
    [[nodiscard]] QFuture<AddOutcome> add(const QString& address, const QString& key);
    // Gives an addon in the list another key.
    [[nodiscard]] QFuture<AddOutcome> changeKey(const QString& id, const QString& key, KeyCheck check);
    void cancelAdding();
    // False when the key could not be removed; the addon then stays.
    [[nodiscard]] bool remove(const QString& id);
    // Removes every addon and key; false when some stayed.
    [[nodiscard]] bool removeAll();
    void setEnabled(const QString& id, bool enabled);
    // The addon said again what it offers.
    void setManifest(const QString& id, const AddonManifest& manifest);
    void moveUp(const QString& id);
    void moveDown(const QString& id);

signals:
    void changed();

private:
    // Asks an addon with these abilities about the key and runs `store` when
    // it takes it.
    [[nodiscard]] QFuture<AddOutcome> askAboutKey(const AddonConnection& connection, AddonAbilities abilities,
                                                  const std::function<AddOutcome()>& store);
    [[nodiscard]] AddOutcome keep(const FoundAddon& found, const QString& key);
    [[nodiscard]] AddOutcome storeKey(const QString& id, const QString& key);
    [[nodiscard]] std::optional<AddonConnection> connectionTo(const PlaybackAddon& addon) const;
    void edit(const QString& id, const std::function<void(PlaybackAddon&)>& change);
    void move(const QString& id, qsizetype distance);
    [[nodiscard]] qsizetype indexOf(const QString& id) const;
    void load();
    [[nodiscard]] bool save(const QList<PlaybackAddon>& addons);

    Dependencies m_deps;
    QList<PlaybackAddon> m_addons;
    RequestScope m_requests;
};

} // namespace lmp::core::addon
