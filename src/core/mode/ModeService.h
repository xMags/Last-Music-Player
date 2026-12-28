#pragma once

#include "core/mode/Capabilities.h"
#include "core/mode/SourceMode.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <optional>
#include <QtGlobal>

namespace lmp::core {
class SettingsStore;
}

namespace lmp::core::account {
class AccountSessionService;
}

namespace lmp::core::db {
class AccountRepository;
}

namespace lmp::core::mode {

// What a remote request captured when it started. Its result is dropped once
// the scope is no longer current.
struct RemoteScope {
    SourceMode mode = SourceMode::LocalOnly;
    quint64 generation = 0;
};

// The current music source: the stored mode, which modes can be used, the
// switch to another source when the account goes away, and the database's
// active library context, which follows every change.
//
// Scope generation: every mode change, change of account owner, and change of
// session state while in Account mode makes every earlier RemoteScope stale.
// It starts at 1, so a restart begins where a fresh service would.
//
// Threading: lives on the GUI thread and is used only there. Settings and
// database writes are short synchronous calls on that thread (the database's
// owner thread).
class ModeService final : public QObject {
    Q_OBJECT

public:
    struct Dependencies {
        SettingsStore& settings;
        account::AccountSessionService& session;
        db::AccountRepository& accounts;
        // Whether Addons takes over when no other source is in use; if not,
        // LocalOnly does.
        bool addonsOffered = false;
    };

    // Every dependency must outlive this object.
    explicit ModeService(const Dependencies& dependencies, QObject* parent = nullptr);

    // Call once before anything else: reads the stored mode (storing one when
    // there is none, or when it names the retired API key mode) and sets the
    // database context. Account starts with the local context until the
    // session names its owner.
    void start();

    [[nodiscard]] SourceMode mode() const { return m_mode; }
    // Which source is chosen, for code that keeps that source's own data
    // (the account library, its sync, its artists). Features ask
    // capabilities() instead; only the mode service and the remote facade
    // compare modes themselves.
    [[nodiscard]] bool accountSelected() const { return m_mode == SourceMode::Account; }
    [[nodiscard]] bool isAvailable(SourceMode mode) const;
    // The current mode is remote and available.
    [[nodiscard]] bool hasRemoteAccess() const;
    // False (and nothing changes) when the mode is not available. Also false
    // when the database refused the account context; the service is then
    // in the source that is left (as after leaving Offline).
    [[nodiscard]] bool setMode(SourceMode mode);
    // Addons can be used, or are in use.
    [[nodiscard]] bool addonsOffered() const { return m_addonsOffered || m_mode == SourceMode::Addons; }
    // Leaves the source in use for the best one that is ready: the account,
    // then the addons. LocalOnly where addons are not offered.
    void turnOffSource();

    // The user's switch for the Melometa addon.
    [[nodiscard]] bool melometaEnabled() const;
    void setMelometaEnabled(bool enabled);
    // Melometa is on, and the addons are the source in use.
    [[nodiscard]] bool melometaInUse() const { return m_mode == SourceMode::Addons && melometaEnabled(); }
    // The same for Radiometa, the built-in addon for live radio, which also
    // works beside some account servers (isRadiometaOffered()).
    [[nodiscard]] bool radiometaEnabled() const;
    void setRadiometaEnabled(bool enabled);
    [[nodiscard]] bool radiometaOffered() const { return isRadiometaOffered(m_mode, m_accountServerFeatures); }
    [[nodiscard]] bool radiometaInUse() const { return radiometaOffered() && radiometaEnabled(); }
    // The source in use has stations of its own, which come before Radiometa's.
    [[nodiscard]] bool otherStationsOffered() const;

    // Whether the user has a playback addon switched on.
    [[nodiscard]] bool playbackAddonReady() const { return m_playbackAddonReady; }
    // One of them is in use and offers this. capabilities() counts Melometa
    // in, which knows nothing of an addon's own songs.
    [[nodiscard]] bool playbackAddonOffers(addon::AddonAbility ability) const
    {
        return m_mode == SourceMode::Addons && m_playbackAddonReady && m_addonAbilities.testFlag(ability);
    }
    // `abilities`: what those switched on offer together.
    void setPlaybackAddonReady(bool ready, addon::AddonAbilities abilities = {});

    void setConnectivity(Connectivity connectivity);
    // What the chosen account server offers beyond the core, or nothing for
    // the built-in service (CapabilityInputs::accountServerFeatures).
    void setAccountServerFeatures(const std::optional<QStringList>& features);
    [[nodiscard]] Capabilities capabilities() const;

    [[nodiscard]] RemoteScope captureScope() const { return {m_mode, m_generation}; }
    [[nodiscard]] bool isCurrent(const RemoteScope& scope) const;

signals:
    // The mode, a mode's availability or the connectivity changed;
    // capabilities() may differ.
    void changed();

private:
    [[nodiscard]] ModeConditions conditions() const;
    [[nodiscard]] SourceMode resolveStoredMode();
    // Stores and publishes the mode and sets the database context; false
    // when the database refused the context.
    bool commitMode(SourceMode mode);
    // The source to use once `gone` no longer is.
    [[nodiscard]] SourceMode sourceWithout(SourceMode gone) const;
    bool applyDatabaseContext();
    void onSessionStateChanged();
    void onOwnerChanged(const QString& ownerId);

    SettingsStore& m_settings;
    account::AccountSessionService& m_session;
    db::AccountRepository& m_accounts;
    const bool m_addonsOffered;

    SourceMode m_mode = SourceMode::LocalOnly;
    bool m_playbackAddonReady = false;
    addon::AddonAbilities m_addonAbilities;
    std::optional<QStringList> m_accountServerFeatures;
    Connectivity m_connectivity;
    quint64 m_generation = 1;
};

} // namespace lmp::core::mode
