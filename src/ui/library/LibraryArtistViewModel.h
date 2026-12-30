#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include "core/library/ArtistFollowService.h"
#include "core/model/Track.h"
#include "ui/library/ArtistAlbumModel.h"

namespace lmp::core {
class PlayerController;
class TrackActions;
} // namespace lmp::core

namespace lmp::core::db {
class LibraryQueries;
}

namespace lmp::ui {

class ToastQueue;
class TrackMenuController;

// The artist chosen on the Library's Artists page (`App.libraryArtist`): its
// saved songs album by album, played as one list, and whether it is followed.
//
// GUI thread only.
class LibraryArtistViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.libraryArtist")

    // What the library lists the artist under; empty while none is chosen.
    Q_PROPERTY(QString key READ key NOTIFY changed FINAL)
    Q_PROPERTY(QString name READ name NOTIFY changed FINAL)
    // "2 albums · 5 songs"; empty without saved songs.
    Q_PROPERTY(QString info READ info NOTIFY changed FINAL)
    Q_PROPERTY(int songCount READ songCount NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::ArtistAlbumModel* albums READ albums CONSTANT FINAL)
    Q_PROPERTY(bool canFollow READ canFollow NOTIFY followChanged FINAL)
    Q_PROPERTY(bool followed READ followed NOTIFY followChanged FINAL)
    Q_PROPERTY(bool followBusy READ followBusy NOTIFY followChanged FINAL)

public:
    struct Parts {
        core::db::LibraryQueries& library;
        core::TrackActions& actions;
        core::PlayerController& player;
        core::ArtistFollowService& follows;
        TrackMenuController& trackMenu;
        ToastQueue& toasts;
    };

    // Everything in `parts` is owned by the composition root and outlives this.
    explicit LibraryArtistViewModel(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] QString key() const { return m_key; }
    [[nodiscard]] QString name() const;
    [[nodiscard]] QString info() const;
    [[nodiscard]] int songCount() const { return static_cast<int>(m_songs.size()); }
    [[nodiscard]] ArtistAlbumModel* albums() { return &m_albums; }
    [[nodiscard]] bool canFollow() const;
    [[nodiscard]] bool followed() const;
    [[nodiscard]] bool followBusy() const { return m_followBusy; }

    // `publicId` is the account service's id for the artist, when it is known.
    Q_INVOKABLE void choose(const QString& key, const QString& publicId = {});
    // Reads the songs again (the library changed).
    void reload();
    Q_INVOKABLE void toggleFollow();
    Q_INVOKABLE void play();
    Q_INVOKABLE void shuffle();
    Q_INVOKABLE void playSong(int album, int row);
    Q_INVOKABLE void likeSong(int album, int row);
    Q_INVOKABLE void prepareSongMenu(int album, int row);

signals:
    void changed();
    // Another artist than before.
    void chosen();
    void followChanged();

private:
    [[nodiscard]] core::FollowableArtist followable() const;
    [[nodiscard]] core::Track songAt(int album, int row) const;
    void followPlayer();

    core::db::LibraryQueries& m_library;
    core::TrackActions& m_actions;
    core::PlayerController& m_player;
    core::ArtistFollowService& m_follows;
    TrackMenuController& m_trackMenu;
    ToastQueue& m_toasts;

    QString m_key;
    QString m_publicId;
    // Album by album, as the page lists them.
    QList<core::Track> m_songs;
    ArtistAlbumModel m_albums;
    bool m_followBusy = false;
};

} // namespace lmp::ui
