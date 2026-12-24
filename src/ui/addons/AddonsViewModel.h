#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::ui {

// The Addons page (App.addons): Melometa, the addon every copy of the app
// has. Addons find music while no other source does; an account, an API key
// or Offline pauses them.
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

public:
    // `mode` outlives this.
    explicit AddonsViewModel(core::mode::ModeService& mode, QObject* parent = nullptr);

    [[nodiscard]] bool melometaOn() const;
    [[nodiscard]] bool paused() const;
    [[nodiscard]] QString pausedText() const;

    Q_INVOKABLE void setMelometaOn(bool on);

signals:
    void changed();

private:
    core::mode::ModeService& m_mode;
};

} // namespace lmp::ui
