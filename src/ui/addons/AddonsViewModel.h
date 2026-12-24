#pragma once

#include "ui/addons/PlaybackAddonModel.h"

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::ui {

// The Addons page (App.addons): Melometa, the addon every copy of the app
// has and which finds music, and the playback addons the user added, which
// play it. An account, an API key or Offline pauses them all.
//
// GUI thread only.
class AddonsViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.addons")

    // Finding music now: switched on, and not paused.
    Q_PROPERTY(bool melometaOn READ melometaOn NOTIFY changed FINAL)
    // Another source is in use, so the switch does nothing.
    Q_PROPERTY(bool paused READ paused NOTIFY changed FINAL)
    // Which source pauses the addons; empty while none does.
    Q_PROPERTY(QString pausedText READ pausedText NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::PlaybackAddonModel* playbackAddons READ playbackAddons CONSTANT FINAL)

public:
    // Both outlive this.
    AddonsViewModel(core::mode::ModeService& mode, core::addon::AddonList& addons, QObject* parent = nullptr);

    [[nodiscard]] bool melometaOn() const;
    [[nodiscard]] bool paused() const;
    [[nodiscard]] QString pausedText() const;

    [[nodiscard]] PlaybackAddonModel* playbackAddons() { return &m_playbackAddons; }

    Q_INVOKABLE void setMelometaOn(bool on);

    // Ends with playbackAddonAdded or addFailed.
    Q_INVOKABLE void addPlaybackAddon(const QString& address, const QString& key);
    Q_INVOKABLE void removePlaybackAddon(const QString& id);
    Q_INVOKABLE void movePlaybackAddonUp(const QString& id);
    Q_INVOKABLE void setPlaybackAddonOn(const QString& id, bool on);

signals:
    void changed();
    void playbackAddonAdded();
    // Why, in words for the user.
    void addFailed(const QString& message);
    void removeFailed(const QString& message);

private:
    [[nodiscard]] static QString failureText(core::addon::AddOutcome outcome);

    core::mode::ModeService& m_mode;
    core::addon::AddonList& m_addons;
    PlaybackAddonModel m_playbackAddons;
};

} // namespace lmp::ui
