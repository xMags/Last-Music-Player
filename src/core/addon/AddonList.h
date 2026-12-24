#pragma once

#include "core/addon/AddonClient.h"

#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>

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
    // It has rows of songs for Home.
    bool offersHome = false;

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
    // An addon, but one that plays nothing or speaks another version.
    Unsupported,
    WrongKey,
    // User data is being cleaned up; nothing was stored.
    Busy,
    StorageFailed,
};

// The playback addons the user added, in the order they are asked. Kept in
// the settings file, their keys in the credential store.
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
    // At least one is switched on.
    [[nodiscard]] bool canPlay() const;
    // Those switched on whose key can be read, in order.
    [[nodiscard]] QList<AddonConnection> connections() const;

    // Asks the address what it is and whether it takes the key, then keeps
    // it, last in the order. An address already in the list keeps its place
    // and gets the new key.
    [[nodiscard]] QFuture<AddOutcome> add(const QString& address, const QString& key);
    // False when the key could not be removed; the addon then stays.
    [[nodiscard]] bool remove(const QString& id);
    // Removes every addon and key; false when some stayed.
    [[nodiscard]] bool removeAll();
    void setEnabled(const QString& id, bool enabled);
    // The addon was asked again what it can do.
    void setOffersHome(const QString& id, bool offersHome);
    void moveUp(const QString& id);

signals:
    void changed();

private:
    [[nodiscard]] QFuture<AddOutcome> checkKey(const AddonManifest& manifest, const AddonConnection& connection);
    [[nodiscard]] AddOutcome keep(const AddonManifest& manifest, const AddonConnection& connection);
    [[nodiscard]] qsizetype indexOf(const QString& id) const;
    void load();
    [[nodiscard]] bool save(const QList<PlaybackAddon>& addons);

    Dependencies m_deps;
    QList<PlaybackAddon> m_addons;
};

} // namespace lmp::core::addon
