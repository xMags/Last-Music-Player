#pragma once

#include "ui/addons/AddAddonViewModel.h"
#include "ui/addons/AddonCardColours.h"
#include "ui/addons/PlaybackAddonModel.h"

#include <QObject>
#include <QString>
#include <QtGlobal>
#include <QtQml/qqmlregistration.h>

namespace lmp::core::addon {
class AddonStatusCheck;
}

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::ui {

// The Addons page (App.addons): the two addons every copy of the app has,
// Melometa, which finds music, and Radiometa, which finds live radio and plays
// it, and the playback addons the user added. An account pauses them, and so
// does playing only the music on this PC.
//
// GUI thread only.
class AddonsViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.addons")

    // Finding music now: switched on, and not paused.
    Q_PROPERTY(bool melometaOn READ melometaOn NOTIFY changed FINAL)
    // The same for live radio.
    Q_PROPERTY(bool radiometaOn READ radiometaOn NOTIFY changed FINAL)
    // Another source is in use, so the switches do nothing.
    Q_PROPERTY(bool paused READ paused NOTIFY changed FINAL)
    // Radiometa may go on beside an account while the others pause.
    Q_PROPERTY(bool radiometaPaused READ radiometaPaused NOTIFY changed FINAL)
    // Any addon is at work; `summary` says how many, or why none is.
    Q_PROPERTY(bool anyOn READ anyOn NOTIFY changed FINAL)
    Q_PROPERTY(QString summary READ summary NOTIFY changed FINAL)
    // Which source pauses the addons, and what brings them back; empty while
    // none does.
    Q_PROPERTY(QString pausedTitle READ pausedTitle NOTIFY changed FINAL)
    Q_PROPERTY(QString pausedText READ pausedText NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::PlaybackAddonModel* playbackAddons READ playbackAddons CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::AddAddonViewModel* adding READ adding CONSTANT FINAL)

public:
    struct Parts {
        core::mode::ModeService& mode;
        core::addon::AddonList& addons;
        core::addon::AddonStatusCheck& status;
        AddonCardColours::FetchPicture fetchPicture;
    };

    // Everything in `parts` outlives this.
    explicit AddonsViewModel(const Parts& parts, QObject* parent = nullptr);

    [[nodiscard]] bool melometaOn() const;
    [[nodiscard]] bool radiometaOn() const;
    [[nodiscard]] bool paused() const;
    [[nodiscard]] bool radiometaPaused() const;
    [[nodiscard]] bool anyOn() const { return countOn() > 0; }
    [[nodiscard]] QString summary() const;
    [[nodiscard]] QString pausedTitle() const;
    [[nodiscard]] QString pausedText() const;

    [[nodiscard]] PlaybackAddonModel* playbackAddons() { return &m_playbackAddons; }
    [[nodiscard]] AddAddonViewModel* adding() { return &m_adding; }

    // Only an open page asks the addons whether they answer.
    Q_INVOKABLE void openPage();
    Q_INVOKABLE void closePage();

    Q_INVOKABLE void setMelometaOn(bool on);
    Q_INVOKABLE void setRadiometaOn(bool on);
    Q_INVOKABLE void removePlaybackAddon(const QString& id);
    Q_INVOKABLE void movePlaybackAddonUp(const QString& id);
    Q_INVOKABLE void movePlaybackAddonDown(const QString& id);
    Q_INVOKABLE void setPlaybackAddonOn(const QString& id, bool on);
    // Asks an addon that could not be reached once more.
    Q_INVOKABLE void retryPlaybackAddon(const QString& id);

signals:
    void changed();
    void removeFailed(const QString& message);

private:
    [[nodiscard]] qsizetype countOn() const;
    void followMode();
    void showCards();
    void lookAtLogos();
    [[nodiscard]] PlaybackAddonModel::Status statusOf(const core::addon::PlaybackAddon& addon) const;
    [[nodiscard]] QString sentenceOf(const core::addon::PlaybackAddon& addon) const;

    core::mode::ModeService& m_mode;
    core::addon::AddonList& m_addons;
    core::addon::AddonStatusCheck& m_status;
    AddonCardColours m_colours;
    PlaybackAddonModel m_playbackAddons;
    AddAddonViewModel m_adding;
    bool m_pageOpen = false;
};

} // namespace lmp::ui
