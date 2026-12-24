#pragma once

#include "core/async/RequestScope.h"
#include "ui/addons/AddAddonViewModel.h"
#include "ui/addons/PlaybackAddonModel.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QtGlobal>
#include <QtQml/qqmlregistration.h>

namespace lmp::core::addon {
class AddonStatusCheck;
}

namespace lmp::core::melometa {
struct DailyLists;
class DailyListsStore;
}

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
    // Another source is in use, so the switches do nothing.
    Q_PROPERTY(bool paused READ paused NOTIFY changed FINAL)
    // Which source pauses the addons, and what brings them back; empty while
    // none does.
    Q_PROPERTY(QString pausedTitle READ pausedTitle NOTIFY changed FINAL)
    Q_PROPERTY(QString pausedText READ pausedText NOTIFY changed FINAL)
    // Covers from the day's lists, for the Melometa card. Empty while
    // Melometa finds no music, so none is asked for then.
    Q_PROPERTY(QList<QUrl> covers READ covers NOTIFY coversChanged FINAL)
    Q_PROPERTY(lmp::ui::PlaybackAddonModel* playbackAddons READ playbackAddons CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::AddAddonViewModel* adding READ adding CONSTANT FINAL)

public:
    struct Parts {
        core::mode::ModeService& mode;
        core::addon::AddonList& addons;
        core::addon::AddonStatusCheck& status;
        core::melometa::DailyListsStore& dailyLists;
    };

    static constexpr qsizetype CoverLimit = 24;

    // Everything in `parts` outlives this.
    explicit AddonsViewModel(const Parts& parts, QObject* parent = nullptr);

    [[nodiscard]] bool melometaOn() const;
    [[nodiscard]] bool paused() const;
    [[nodiscard]] QString pausedTitle() const;
    [[nodiscard]] QString pausedText() const;
    [[nodiscard]] QList<QUrl> covers() const { return m_covers; }

    [[nodiscard]] PlaybackAddonModel* playbackAddons() { return &m_playbackAddons; }
    [[nodiscard]] AddAddonViewModel* adding() { return &m_adding; }

    // Only an open page asks the addons whether they answer.
    Q_INVOKABLE void openPage();
    Q_INVOKABLE void closePage();

    Q_INVOKABLE void setMelometaOn(bool on);
    Q_INVOKABLE void removePlaybackAddon(const QString& id);
    Q_INVOKABLE void movePlaybackAddonUp(const QString& id);
    Q_INVOKABLE void movePlaybackAddonDown(const QString& id);
    Q_INVOKABLE void setPlaybackAddonOn(const QString& id, bool on);
    // Asks an addon that could not be reached once more.
    Q_INVOKABLE void retryPlaybackAddon(const QString& id);

signals:
    void changed();
    void coversChanged();
    void removeFailed(const QString& message);

private:
    void followMode();
    void showCards();
    void loadCovers();
    void showCovers(const QList<QUrl>& covers);
    [[nodiscard]] PlaybackAddonModel::Status statusOf(const core::addon::PlaybackAddon& addon) const;
    [[nodiscard]] static QList<QUrl> coversIn(const core::melometa::DailyLists& lists);

    core::mode::ModeService& m_mode;
    core::addon::AddonList& m_addons;
    core::addon::AddonStatusCheck& m_status;
    core::melometa::DailyListsStore& m_dailyLists;
    PlaybackAddonModel m_playbackAddons;
    AddAddonViewModel m_adding;
    bool m_pageOpen = false;
    QList<QUrl> m_covers;
    core::RequestScope m_coverRequests;
};

} // namespace lmp::ui
