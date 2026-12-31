#pragma once

#include "ui/images/RadioArt.h"
#include "ui/tracks/TrackListModel.h"

#include <QColor>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <functional>

namespace lmp::core {
class PlayerController;
class TrackActions;
} // namespace lmp::core

namespace lmp::ui {

class PlayerBarViewModel;
class TrackMenuController;

// What stands beside a radio station while it plays (App.liveRadio), in the
// place of Up Next and the lyrics, which only songs have: the stations to
// change to. They are the saved ones or, while none is saved, those the
// station was started among.
//
// GUI thread only.
class LiveRadioViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.liveRadio")

    Q_PROPERTY(lmp::ui::TrackListModel* stations READ stations CONSTANT FINAL)
    // What `stations` are, in words.
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    // There is a station to change to beside the playing one.
    Q_PROPERTY(bool hasOthers READ hasOthers NOTIFY changed FINAL)
    // The song the station says it plays now; empty while it names none.
    Q_PROPERTY(QString song READ song NOTIFY songChanged FINAL)
    // The playing station's colours, behind it in the full-screen player.
    Q_PROPERTY(QColor edge READ edge NOTIFY changed FINAL)
    Q_PROPERTY(QColor middle READ middle NOTIFY changed FINAL)

public:
    // All outlive this. `bar` tells which station is shown, also when another
    // device plays it. `search` opens the search page with these words.
    LiveRadioViewModel(PlayerBarViewModel& bar, core::PlayerController& player, core::TrackActions& actions,
                       TrackMenuController& trackMenu, std::function<void(const QString& words)> search,
                       QObject* parent = nullptr);

    [[nodiscard]] TrackListModel* stations() { return &m_stations; }
    [[nodiscard]] QString title() const;
    [[nodiscard]] bool hasOthers() const { return m_hasOthers; }
    [[nodiscard]] QString song() const;
    [[nodiscard]] QColor edge() const { return m_colours.edge; }
    [[nodiscard]] QColor middle() const { return m_colours.middle; }

    Q_INVOKABLE void play(int row);
    Q_INVOKABLE void prepareMenu(int row);
    Q_INVOKABLE void findSong();

signals:
    void changed();
    void songChanged();

private:
    void gather();
    [[nodiscard]] QList<core::Track> startedAmong() const;
    void show(const QList<core::Track>& stations, const core::Track& onAir, bool areSaved);

    PlayerBarViewModel& m_bar;
    core::PlayerController& m_player;
    core::TrackActions& m_actions;
    TrackMenuController& m_trackMenu;
    const std::function<void(const QString&)> m_search;
    TrackListModel m_stations;
    RadioColours m_colours;
    bool m_showsSaved = false;
    bool m_hasOthers = false;
};

} // namespace lmp::ui
