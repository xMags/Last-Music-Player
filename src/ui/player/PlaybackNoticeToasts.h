#pragma once

#include <QObject>
#include <QString>

#include "core/playback/PlayerController.h"

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::ui {

class ToastQueue;

// Shows the player's notices about remote songs as toasts, in the words
// earlier versions used. Where playback addons play, the toast says what is
// wrong with the addon, and a song that only lacks a source asks for one
// instead of showing a toast.
//
// GUI thread only.
class PlaybackNoticeToasts final : public QObject {
    Q_OBJECT

public:
    // All outlive this object.
    PlaybackNoticeToasts(core::PlayerController& player, const core::mode::ModeService& mode, ToastQueue& toasts,
                         QObject* parent = nullptr);

    // The toast text for a notice about `title` (may be empty).
    [[nodiscard]] static QString text(core::PlayerController::PlaybackNotice notice, const QString& title);
    // The toast text for a song a playback addon did not play, by why.
    [[nodiscard]] static QString addonText(core::FailureKind reason, const QString& title);

    // Tells that the song's file is gone.
    void showFileMissing(const core::Track& track);

signals:
    // A song was asked for that plays once the user adds a playback source.
    void playbackSourceNeeded();

private:
    void show(core::PlayerController::PlaybackNotice notice, const core::Track& track, core::FailureKind reason);

    const core::mode::ModeService& m_mode;
    ToastQueue& m_toasts;
};

} // namespace lmp::ui
