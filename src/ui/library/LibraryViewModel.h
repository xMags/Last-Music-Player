#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <functional>

#include "core/db/LibraryQueryTypes.h"
#include "ui/library/CollectionCardModel.h"
#include "ui/menus/MenuItemListModel.h"
#include "ui/tracks/TrackListModel.h"

namespace lmp::core {
class ArtistFollowService;
class CollectionActions;
class HomeMixService;
class LibraryScanner;
class PlayerController;
class SettingsStore;
class TrackActions;
} // namespace lmp::core

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::core::db {
class GroupQueries;
class LibraryQueries;
} // namespace lmp::core::db

namespace lmp::ui {

class Navigator;
class ShareController;
class TrackMenuController;

// The Library (`App.library`): its pages Recently added, Artists, Albums,
// Songs and Playlists, which the sidebar lists one below the other
// (Downloads is OfflineViewModel's). Each shows the local library, read from the
// legacy queries. A card opens its collection page; a song plays in its list.
//
// The page is kept in the history entry (Back returns to it), and only the one
// on show is read again when it opens.
//
// GUI thread only.
class LibraryViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.library")

    // "recent", "artists", "albums", "songs" or "playlists".
    Q_PROPERTY(QString tab READ tab WRITE setTab NOTIFY tabChanged FINAL)
    Q_PROPERTY(QString title READ title NOTIFY tabChanged FINAL)
    // The Playlists page shows only the generated mixes (Home's "See all").
    Q_PROPERTY(bool onlyMixes READ onlyMixes NOTIFY tabChanged FINAL)
    // What the page on show is searched for; opening another page empties it.
    Q_PROPERTY(QString findText READ findText WRITE setFindText NOTIFY findTextChanged FINAL)
    // The newest albums by when they were added: one map per group with its
    // "title" and "cards" (a CollectionCardModel, empty for a group with none).
    Q_PROPERTY(QVariantList recentGroups READ recentGroups CONSTANT FINAL)
    Q_PROPERTY(int recentCount READ recentCount NOTIFY contentChanged FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* playlists READ playlists CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* mixes READ mixes CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* albums READ albums CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* artists READ artists CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::TrackListModel* songs READ songs CONSTANT FINAL)
    // The order each page is in, by the names SettingKeys.h gives them.
    Q_PROPERTY(QString albumsSort READ albumsSort NOTIFY sortChanged FINAL)
    Q_PROPERTY(QString artistsSort READ artistsSort NOTIFY sortChanged FINAL)
    Q_PROPERTY(QString songsSort READ songsSort NOTIFY sortChanged FINAL)
    // The songs run the other way round than their sort does by itself.
    Q_PROPERTY(bool songsReversed READ songsReversed NOTIFY sortChanged FINAL)
    // The songs as covers instead of a table.
    Q_PROPERTY(bool songsAsCovers READ songsAsCovers NOTIFY sortChanged FINAL)
    // "all", "files" (the user's own) or "downloads".
    Q_PROPERTY(QString songsShown READ songsShown NOTIFY tabChanged FINAL)
    // The library has no songs at all (the empty state with a folder button).
    Q_PROPERTY(bool empty READ empty NOTIFY contentChanged FINAL)
    // Whether songs can be kept on this PC now.
    Q_PROPERTY(bool canDownload READ canDownload NOTIFY contentChanged FINAL)
    // A playlist, mix, album or genre card's menu (library.ts
    // openCardActionsMenu): Play now, Play next, Add to queue, Shuffle,
    // Download, then Share.
    Q_PROPERTY(lmp::ui::MenuItemListModel* cardMenu READ cardMenu CONSTANT FINAL)
    // The orders of the page on show, the chosen one ticked.
    Q_PROPERTY(lmp::ui::MenuItemListModel* sortMenu READ sortMenu CONSTANT FINAL)

public:
    struct Parts {
        core::db::LibraryQueries& library;
        core::db::GroupQueries& groups;
        core::TrackActions& actions;
        core::CollectionActions& collections;
        core::HomeMixService& mixes;
        core::PlayerController& player;
        core::LibraryScanner& scanner;
        TrackMenuController& trackMenu;
        Navigator& navigator;
        // A card menu's Download (where songs can be kept) and Share; any
        // may be missing, and its item is left out then.
        const core::mode::ModeService* mode = nullptr;
        ShareController* share = nullptr;
        std::function<bool(const QString&, const QString&, const QString&, const QList<core::Track>&)> download = {};
        // Keeps the page and the sorts between runs; may be missing.
        core::SettingsStore* settings = nullptr;
        // Marks the favourite artists; may be missing.
        const core::ArtistFollowService* follows = nullptr;
    };

    // Everything in `parts` is owned by the composition root and outlives this.
    explicit LibraryViewModel(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] QString tab() const { return m_tab; }
    void setTab(const QString& tab);
    [[nodiscard]] QString title() const;
    [[nodiscard]] bool onlyMixes() const { return m_onlyMixes; }
    [[nodiscard]] QString findText() const { return m_findText; }
    void setFindText(const QString& text);
    [[nodiscard]] QVariantList recentGroups();
    [[nodiscard]] int recentCount() const;
    [[nodiscard]] CollectionCardModel* playlists() { return &m_playlists; }
    [[nodiscard]] CollectionCardModel* mixes() { return &m_mixCards; }
    [[nodiscard]] CollectionCardModel* albums() { return &m_albums; }
    [[nodiscard]] CollectionCardModel* artists() { return &m_artists; }
    [[nodiscard]] TrackListModel* songs() { return &m_songs; }
    [[nodiscard]] QString albumsSort() const { return m_albumsSort; }
    [[nodiscard]] QString artistsSort() const { return m_artistsSort; }
    [[nodiscard]] QString songsSort() const { return m_songsSort; }
    [[nodiscard]] bool songsReversed() const { return m_songsReversed; }
    [[nodiscard]] bool songsAsCovers() const { return m_songsAsCovers; }
    [[nodiscard]] QString songsShown() const { return m_songsShown; }
    [[nodiscard]] bool canDownload() const;
    [[nodiscard]] bool empty() const { return m_empty; }

    // Reads every page again (a scan finished, the source changed).
    Q_INVOKABLE void refresh();
    // The library changed: reads the page in view again. Any other reads
    // itself when it is opened.
    void followLibrary();
    // Sorts the page on show by `sort`; the songs' own order again turns it round.
    Q_INVOKABLE void sortBy(const QString& sort);
    // Fills sortMenu for the page on show; false when it has no orders.
    Q_INVOKABLE bool prepareSortMenu();
    // An item of sortMenu was chosen.
    Q_INVOKABLE void chooseSort(const QString& itemId);
    // A card was chosen. `list` is "playlists", "mixes", "albums" or "artists".
    Q_INVOKABLE void openCard(const QString& list, int row);
    Q_INVOKABLE void openCollection(const QString& kind, const QString& key, const QString& title);
    Q_INVOKABLE void playCollection(const QString& kind, const QString& key);
    [[nodiscard]] MenuItemListModel* cardMenu() { return &m_cardMenu; }
    [[nodiscard]] MenuItemListModel* sortMenu() { return &m_sortMenu; }
    // Fills cardMenu for a playlist, mix, album or genre.
    Q_INVOKABLE void prepareCollectionMenu(const QString& kind, const QString& key, const QString& title);
    // An account artist's card menu (openArtistActionsMenu): the saved
    // songs' Play, Play next, Add to queue, Shuffle and Download, then Add to
    // or Remove from favourites and View artist, which the page runs itself ("follow",
    // "details"). False for no name.
    Q_INVOKABLE bool prepareArtistMenu(const QString& name, bool followed);
    Q_INVOKABLE void triggerCardMenu(const QString& itemId);
    // A song of Songs was chosen: it plays in its list.
    Q_INVOKABLE void playSong(const QString& list, int row);
    Q_INVOKABLE void likeSong(const QString& list, int row);
    // Fills App.trackMenu for the song; the page opens the menu.
    Q_INVOKABLE void prepareSongMenu(const QString& list, int row);

    // The newest albums Recently added goes back to.
    static constexpr int RecentLimit = 60;

signals:
    void tabChanged();
    void findTextChanged();
    void sortChanged();
    void contentChanged();

private:
    // Every song of a card, as its page lists them.
    [[nodiscard]] QList<core::Track> tracksOf(const QString& kind, const QString& key);
    [[nodiscard]] TrackListModel* listNamed(const QString& list);
    void readPage(const QString& page);
    void readPlaylists();
    void readAlbums();
    void readArtists();
    void readSongs();
    void updateEmpty();
    void showTab(const QString& tab);
    void setSongsAsCovers(bool covers);
    void showSongs(const QString& which);
    // The songs page can be narrowed: it lists songs of two kinds, or it already is.
    [[nodiscard]] bool canNarrowSongs();
    // The songs page holds the account's songs beside the ones on this PC.
    [[nodiscard]] bool listsAccountSongs() const;
    void saveChoice(QLatin1StringView key, const QString& value);
    // Whether `card` is among what the page is searched for.
    [[nodiscard]] bool isFound(const CollectionCardModel::Card& card) const;
    [[nodiscard]] QList<CollectionCardModel::Card> found(const QList<CollectionCardModel::Card>& cards) const;
    [[nodiscard]] QString searchFor(const QString& page) const;
    void followPlayer();
    void onLiked(const QString& sourceKey, bool liked);
    void followNavigator();
    // The page last opened (LibraryTab), or Recently added.
    [[nodiscard]] QString savedTab() const;

    core::db::LibraryQueries& m_library;
    core::db::GroupQueries& m_groups;
    core::TrackActions& m_actions;
    core::HomeMixService& m_mixes;
    core::PlayerController& m_player;
    TrackMenuController& m_trackMenu;
    Navigator& m_navigator;

    QString m_tab = QStringLiteral("recent");
    bool m_onlyMixes = false;
    QString m_findText;
    CollectionCardModel m_playlists;
    CollectionCardModel m_mixCards;
    CollectionCardModel m_albums;
    CollectionCardModel m_artists;
    // Recently added, newest group first (AddedWhen).
    std::array<CollectionCardModel, 4> m_recent;
    // What m_songs was last read with.
    core::db::TrackQuery m_songsQuery;
    TrackListModel m_songs;
    MenuItemListModel m_cardMenu;
    MenuItemListModel m_sortMenu;
    QString m_menuKind;
    QString m_menuKey;
    QString m_menuTitle;
    const core::mode::ModeService* m_mode = nullptr;
    const core::ArtistFollowService* m_follows = nullptr;
    ShareController* m_share = nullptr;
    std::function<bool(const QString&, const QString&, const QString&, const QList<core::Track>&)> m_download;
    core::SettingsStore* m_settings = nullptr;
    QString m_albumsSort;
    QString m_artistsSort;
    QString m_songsSort;
    bool m_songsReversed = false;
    bool m_songsAsCovers = false;
    // What the listener chose to see, and what the page shows of it now.
    QString m_songsChoice;
    QString m_songsShown;
    bool m_empty = false;
};

} // namespace lmp::ui
