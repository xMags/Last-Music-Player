#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <optional>

#include "core/model/Track.h"
#include "ui/catalog/CatalogCardModel.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/catalog/SingleSongLookup.h"
#include "ui/home/CountryCardModel.h"
#include "ui/home/HomeCatalogFeed.h"
#include "ui/home/HomeListModels.h"
#include "ui/home/WorldCountryPicker.h"
#include "ui/library/CollectionCardModel.h"
#include "ui/menus/MenuItemListModel.h"
#include "ui/tracks/TrackListModel.h"

namespace lmp::core {
class CollectionActions;
class HomeMixService;
class LibraryScanner;
class PlayerController;
class TrackActions;
} // namespace lmp::core

namespace lmp::core::db {
class LibraryQueries;
}

namespace lmp::core::catalog {
class CatalogService;
}

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::core::account {
class AccountSessionService;
class MusicSyncService;
} // namespace lmp::core::account

namespace lmp::core::melometa {
class DailyListsSource;
class HomeCountry;
class SimilarSongs;
}

namespace lmp::core::addon {
class AddonHomeRows;
class PersonalRows;
struct ListenerTaste;
}

namespace lmp::core::home {
struct HomeLayoutTier;
}

namespace lmp::ui {

class AddonHome;
class WorldHome;

class Navigator;
class ShareController;
class TrackMenuController;

// Home (`App.home`): the greeting with its time of day, the "Jump back in"
// card for the last song played with shortcuts to the user's own playlists,
// then four tiers: For you (the generated mixes, Listen Again), New and
// trending, Explore (moods to charts) and From your library (Most Played from
// three songs, Liked Songs, Recently Added). The two in the middle need music
// from elsewhere. Sections with nothing to show are left out. An empty library
// shows an empty state that offers to choose a music folder.
//
// GUI thread only.
class HomeViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.home")

    // "sunrise", "sun", "sunset" or "moon", and its salutation.
    Q_PROPERTY(QString greetingTime READ greetingTime NOTIFY greetingChanged FINAL)
    Q_PROPERTY(QString salutation READ salutation NOTIFY greetingChanged FINAL)
    Q_PROPERTY(bool hasHero READ hasHero NOTIFY contentChanged FINAL)
    Q_PROPERTY(QString heroTitle READ heroTitle NOTIFY contentChanged FINAL)
    Q_PROPERTY(QString heroArtist READ heroArtist NOTIFY contentChanged FINAL)
    Q_PROPERTY(QUrl heroArtworkUrl READ heroArtworkUrl NOTIFY contentChanged FINAL)
    Q_PROPERTY(QString heroArtworkId READ heroArtworkId NOTIFY contentChanged FINAL)
    // Whether a radio can start from the hero's song.
    Q_PROPERTY(bool heroHasRadio READ heroHasRadio NOTIFY contentChanged FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* quickTiles READ quickTiles CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::HomeMixListModel* mixes READ mixes CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::TrackListModel* listenAgain READ listenAgain CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::TrackListModel* mostPlayed READ mostPlayed CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::TrackListModel* liked READ liked CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::TrackListModel* recentlyAdded READ recentlyAdded CONSTANT FINAL)
    // The app's own sections of the world's music; null without its lists.
    Q_PROPERTY(lmp::ui::WorldCountryPicker* worldCountry READ worldCountry CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* worldGenres READ worldGenres CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* worldMoods READ worldMoods CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* worldDecades READ worldDecades CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CountryCardModel* worldCountries READ worldCountries CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::HomeSectionListModel* sections READ sections CONSTANT FINAL)
    // The menu of a mix card or a shortcut tile (Home's own items).
    Q_PROPERTY(lmp::ui::MenuItemListModel* cardMenu READ cardMenu CONSTANT FINAL)
    Q_PROPERTY(bool empty READ empty NOTIFY contentChanged FINAL)
    // The world's lists are still being asked for, and there are none yet.
    Q_PROPERTY(bool worldLoading READ worldLoading NOTIFY contentChanged FINAL)
    // The catalogue tiers (Account mode): loading, a failure with nothing
    // shown, the skeleton while nothing is shown, an older copy shown after a
    // failed refresh, and the region's name.
    Q_PROPERTY(bool catalogLoading READ catalogLoading NOTIFY catalogChanged FINAL)
    Q_PROPERTY(QString catalogError READ catalogError NOTIFY catalogChanged FINAL)
    Q_PROPERTY(bool catalogSkeleton READ catalogSkeleton NOTIFY catalogChanged FINAL)
    Q_PROPERTY(bool catalogCached READ catalogCached NOTIFY catalogChanged FINAL)
    Q_PROPERTY(QString regionName READ regionName NOTIFY catalogChanged FINAL)

public:
    using Clock = std::function<QDateTime()>;

    struct Parts {
        core::db::LibraryQueries& library;
        core::TrackActions& actions;
        core::CollectionActions& collections;
        core::PlayerController& player;
        core::LibraryScanner& scanner;
        core::HomeMixService& mixes;
        TrackMenuController& trackMenu;
        Navigator& navigator;
        Clock now;
        // Account mode's catalogue tiers and the service's Home layout; all
        // or none (then Home has its local sections only).
        core::catalog::CatalogService* catalog = nullptr;
        core::mode::ModeService* mode = nullptr;
        core::account::MusicSyncService* sync = nullptr;
        core::account::AccountSessionService* session = nullptr;
        // Melometa's part, shown while it finds music; all or none.
        core::melometa::DailyListsSource* dailyLists = nullptr;
        core::melometa::HomeCountry* homeCountry = nullptr;
        core::melometa::SimilarSongs* similarSongs = nullptr;
        // Whether the lists are being downloaded; without it they never are.
        std::function<bool()> listsToCome = {};
        // The rows of the user's playback addons, shown in Addons mode.
        core::addon::AddonHomeRows* addonRows = nullptr;
        // What those addons know for the listener's own songs and artists.
        core::addon::PersonalRows* personalRows = nullptr;
        // A card menu's Share (a list link) and Download; either may be
        // missing, and its item is left out then.
        ShareController* share = nullptr;
        std::function<bool(const QString&, const QString&, const QString&, const QList<core::Track>&)> download = {};
    };

    // Shelf lengths (home.ts and the current app: twelve songs a row).
    static constexpr int ShelfLength = 12;
    static constexpr int QuickTileLimit = 6;
    static constexpr int QuickTileColumns = 3;
    // Most Played shows from this many songs.
    static constexpr int MostPlayedMinimum = 3;
    // The newest liked songs that say which artists the listener loves.
    static constexpr int LikedSongsWeighed = 200;

    // Everything in `parts` is owned by the composition root and outlives this.
    explicit HomeViewModel(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] QString greetingTime() const { return m_greetingTime; }
    [[nodiscard]] QString salutation() const;
    [[nodiscard]] bool hasHero() const { return m_hero.has_value(); }
    [[nodiscard]] QString heroTitle() const;
    [[nodiscard]] QString heroArtist() const;
    [[nodiscard]] QUrl heroArtworkUrl() const;
    [[nodiscard]] QString heroArtworkId() const;
    [[nodiscard]] bool heroHasRadio() const;
    [[nodiscard]] CollectionCardModel* quickTiles() { return &m_quickTiles; }
    [[nodiscard]] HomeMixListModel* mixes() { return &m_mixCards; }
    [[nodiscard]] TrackListModel* listenAgain() { return &m_listenAgain; }
    [[nodiscard]] TrackListModel* mostPlayed() { return &m_mostPlayed; }
    [[nodiscard]] TrackListModel* liked() { return &m_liked; }
    [[nodiscard]] TrackListModel* recentlyAdded() { return &m_recentlyAdded; }
    [[nodiscard]] WorldCountryPicker* worldCountry();
    [[nodiscard]] CollectionCardModel* worldMoods();
    [[nodiscard]] CollectionCardModel* worldGenres();
    [[nodiscard]] CollectionCardModel* worldDecades();
    [[nodiscard]] CountryCardModel* worldCountries();
    [[nodiscard]] HomeSectionListModel* sections() { return &m_sections; }
    [[nodiscard]] MenuItemListModel* cardMenu() { return &m_cardMenu; }
    [[nodiscard]] bool empty() const;
    [[nodiscard]] bool worldLoading() const;
    [[nodiscard]] bool catalogLoading() const;
    [[nodiscard]] QString catalogError() const;
    [[nodiscard]] bool catalogSkeleton() const;
    [[nodiscard]] bool catalogCached() const;
    [[nodiscard]] QString regionName() const;

    // The page opens: everything is read again and stands in its usual order.
    Q_INVOKABLE void open();
    // Reads every section again (the library changed). What the page shows
    // already keeps its place; what is new follows it.
    Q_INVOKABLE void refresh();
    // What the account's server has for the app's own sections; nothing while
    // Home isn't the account's.
    [[nodiscard]] std::optional<core::melometa::DailyLists> servedLists() const;
    // The download of the first lists started or ended.
    void followListsDownload();
    // The part of the day, from the clock (the page checks it now and then).
    Q_INVOKABLE void refreshGreeting();

    Q_INVOKABLE void playHero();
    // The hero's Radio: a mix started from its song.
    Q_INVOKABLE void startHeroRadio();
    Q_INVOKABLE void prepareHeroMenu();
    // A song of a shelf ("listenAgain", "mostPlayed", "liked",
    // "recentlyAdded", or an addon row's key).
    Q_INVOKABLE void playSong(const QString& shelf, int row);
    Q_INVOKABLE void prepareSongMenu(const QString& shelf, int row);
    Q_INVOKABLE void likeSong(const QString& shelf, int row);
    Q_INVOKABLE void openMood(int row);
    Q_INVOKABLE void openGenre(int row);
    Q_INVOKABLE void openDecade(int row);
    Q_INVOKABLE void openCountry(int row);
    // A section's "See all".
    Q_INVOKABLE void seeAll(const QString& shelf);
    Q_INVOKABLE void playMix(int row);
    Q_INVOKABLE void prepareMixMenu(int row);
    Q_INVOKABLE void playQuickTile(int row);
    Q_INVOKABLE void prepareQuickTileMenu(int row);
    // An item of cardMenu was chosen.
    Q_INVOKABLE void triggerCardMenu(const QString& itemId);

    // An addon row's songs; null for another section.
    Q_INVOKABLE lmp::ui::TrackListModel* addonSongs(const QString& key);

    // A catalogue section's cards ("catalog" and "charts" sections).
    Q_INVOKABLE lmp::ui::CatalogCardModel* catalogShelf(const QString& key);
    Q_INVOKABLE lmp::ui::ChartCardModel* chartRow(const QString& key);
    // A chart row's title ("genreCharts", "cityCharts", WorldHome::TopCharts),
    // for its Charts page.
    Q_INVOKABLE QString chartsTitle(const QString& key) const;
    // A catalogue card: a song plays with the shelf's other songs, a single
    // plays as its one song, and anything else opens its page.
    Q_INVOKABLE void playCatalogCard(const QString& key, int row);
    // A chart card opens the chart.
    Q_INVOKABLE void openChart(const QString& key, int row);
    Q_INVOKABLE void retryCatalog();
    // Home is no longer shown: a pending catalogue retry waits.
    Q_INVOKABLE void leave();

    // The part of the day for an hour (home.ts greetingTime).
    [[nodiscard]] static QString greetingTimeFor(int hour);

signals:
    void greetingChanged();
    void contentChanged();
    void catalogChanged();

private:
    using Section = HomeSectionListModel::Section;

    // Download and Share at the end of a card menu (when available).
    void appendCollectionItems(QList<MenuItemListModel::Item>& items, bool songs) const;
    [[nodiscard]] TrackListModel* shelfNamed(const QString& shelf);
    // Every song shelf Home has.
    [[nodiscard]] QList<TrackListModel*> songShelves();
    void readMixes();
    void readQuickTiles();
    void readSections();
    [[nodiscard]] QList<Section> heroSections() const;
    // One of the shelves of the user's own songs; nothing while it is empty.
    [[nodiscard]] std::optional<Section> localSection(const QString& key) const;
    [[nodiscard]] QList<Section> localSections(const QString& tier) const;
    // The play history: the hero song, Listen Again and Most Played.
    void loadHistory();
    // A play reached the history (here or, synced, on another device): the
    // hero and the history shelves follow it while Home is open.
    void followHistory();
    // The account's Home, in the order its server's layout says.
    [[nodiscard]] QList<Section> accountSections() const;
    [[nodiscard]] QList<Section> accountTier(const core::home::HomeLayoutTier& tier) const;
    // By its key in the layout; nothing while it is empty.
    [[nodiscard]] std::optional<Section> accountSection(const QString& key) const;
    // How loading the catalogue went, while there is something to say.
    [[nodiscard]] QList<Section> catalogStatusSections() const;
    // Rows of the account's server that stand on Home as they are.
    [[nodiscard]] QList<Section> servedSections(const QList<core::catalog::Shelf>& shelves) const;
    // The app's own sections follow the source of music: the server's lists,
    // or none until the addons' are read.
    void followWorldSource();
    [[nodiscard]] bool accountHome() const;
    [[nodiscard]] bool worldHome() const;
    [[nodiscard]] bool addonHome() const;
    [[nodiscard]] core::addon::ListenerTaste readTaste();
    // A mood's, a genre's or a decade's page.
    void openTile(const CollectionCardModel::Card& tile);
    // What the page of all of a shelf can show before its list has come.
    [[nodiscard]] catalog_routes::ShelfLook lookOf(const QString& shelf);
    void loadFromAddons();
    // Home shows other songs of the addons than before.
    void showAddonSongs();
    void followPlayer();
    [[nodiscard]] QList<core::Track> tracksOf(const QString& kind, const QString& key);
    void openCollection(const QString& kind, const QString& key, const QString& title);
    void openCatalogItem(const core::catalog::CatalogItem& item);

    core::db::LibraryQueries& m_library;
    core::TrackActions& m_actions;
    core::PlayerController& m_player;
    core::HomeMixService& m_mixService;
    TrackMenuController& m_trackMenu;
    Navigator& m_navigator;
    Clock m_now;
    QTimer m_greetingTimer;
    // Runs refresh() once at the next turn of the event loop. Signals that
    // change what Home shows start it, so a burst of them (a confirmed
    // session announces the mode, then the account) reads Home once.
    QTimer m_refreshSoon;
    core::mode::ModeService* m_mode = nullptr;
    core::account::MusicSyncService* m_sync = nullptr;
    core::account::AccountSessionService* m_session = nullptr;
    ShareController* m_share = nullptr;
    std::function<bool(const QString&, const QString&, const QString&, const QList<core::Track>&)> m_download;
    // Account mode's catalogue; null without one.
    HomeCatalogFeed* m_feed = nullptr;
    // The app's own sections of the world's music; null without its lists.
    WorldHome* m_world = nullptr;
    // The playback addons' part; null without their rows.
    core::addon::AddonHomeRows* m_addonRows = nullptr;
    AddonHome* m_addonHome = nullptr;
    core::addon::PersonalRows* m_personalRows = nullptr;
    AddonHome* m_personalHome = nullptr;
    // The song of a single that was clicked; made with the feed.
    SingleSongLookup* m_singleSongs = nullptr;

    QString m_greetingTime;
    std::optional<core::Track> m_hero;
    QList<core::Track> m_history;
    CollectionCardModel m_quickTiles;
    HomeMixListModel m_mixCards;
    TrackListModel m_listenAgain;
    TrackListModel m_mostPlayed;
    TrackListModel m_liked;
    TrackListModel m_recentlyAdded;
    HomeSectionListModel m_sections;
    MenuItemListModel m_cardMenu;
    bool m_empty = false;
    // The online sections and the mixes as they stand on the page, by key.
    QStringList m_onlineOrder;
    QStringList m_mixOrder;
    // What cardMenu acts on: a mix id, or a tile's collection.
    QString m_menuKind;
    QString m_menuKey;
    QString m_menuTitle;
};

} // namespace lmp::ui
