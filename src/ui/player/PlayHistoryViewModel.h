#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

#include "ui/tracks/TrackListModel.h"

namespace lmp::core {
class PlayerController;
class TrackActions;
namespace db {
class LibraryQueries;
}
} // namespace lmp::core

namespace lmp::ui {

class TrackMenuController;

// The songs played, the latest first and each once (`App.history`), in the side
// panel's History. The list can be long, so it is read only while it is on show
// and follows the plays only then.
//
// GUI thread only.
class PlayHistoryViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.history")

    Q_PROPERTY(lmp::ui::TrackListModel* songs READ songs CONSTANT FINAL)
    Q_PROPERTY(bool shown READ isShown WRITE setShown NOTIFY shownChanged FINAL)

public:
    // Every service must outlive the view model.
    struct Parts {
        core::db::LibraryQueries& library;
        core::PlayerController& player;
        core::TrackActions& actions;
        TrackMenuController& trackMenu;
    };

    explicit PlayHistoryViewModel(const Parts& parts, QObject* parent = nullptr);

    [[nodiscard]] TrackListModel* songs() { return &m_songs; }
    [[nodiscard]] bool isShown() const { return m_isShown; }
    void setShown(bool shown);

    // Reads the songs again while they are on show.
    void refresh();

    // Plays the song with the rest of the history to follow.
    Q_INVOKABLE void play(int row);
    // Fills App.trackMenu for the song; the panel opens the menu.
    Q_INVOKABLE void prepareMenu(int row);

signals:
    void shownChanged();

private:
    [[nodiscard]] bool hasRow(int row) const;
    void followPlayer();

    Parts m_parts;
    TrackListModel m_songs;
    bool m_isShown = false;
};

} // namespace lmp::ui
