#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

#include "core/mode/SourceChoice.h"

namespace lmp::core {
class SettingsStore;
}

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::ui {

// The page of the first start (`App.firstRun`), shown before the shell
// (core::mode::shouldOfferSourceChoice): signing in, or going on without an
// account, where the addons find the music. SourceChoiceSeen records that it
// was answered.
//
// GUI thread only.
class FirstRunViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.firstRun")

    Q_PROPERTY(bool shown READ shown NOTIFY shownChanged FINAL)

public:
    struct Parts {
        core::SettingsStore& settings;
        core::mode::ModeService& mode;
    };

    // Everything in `parts` is owned by the composition root and outlives this.
    explicit FirstRunViewModel(const Parts& parts, QObject* parent = nullptr);

    // Decides at launch whether the page shows; stores SourceChoiceSeen as
    // false when it does.
    void decide(const core::mode::SourceChoiceInputs& inputs);

    [[nodiscard]] bool shown() const { return m_shown; }

    // Goes on to the app without an account.
    Q_INVOKABLE void finish();

signals:
    void shownChanged();

private:
    void onModeChanged();

    core::SettingsStore& m_settings;
    core::mode::ModeService& m_mode;
    bool m_shown = false;
};

} // namespace lmp::ui
