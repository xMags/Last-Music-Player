#pragma once

#include <QTimer>
#include <QUrl>

#include <QPointer>

#include <memory>

#include "core/account/AccountClient.h"
#include "core/account/AccountDataLifecycleService.h"
#include "core/account/AccountServerChoice.h"
#include "core/account/AccountLibraryEditor.h"
#include "core/account/AccountSessionService.h"
#include "core/account/AccountSignOutCoordinator.h"
#include "core/account/AccountSyncScheduler.h"
#include "core/account/MusicSyncService.h"
#include "core/account/ScopedCredentialStore.h"
#include "core/account/SecretStore.h"
#include "core/app/AppPaths.h"
#include "core/catalog/CatalogClient.h"
#include "core/home/HomeModel.h"
#include "core/home/ServedWorld.h"
#include "core/catalog/CatalogService.h"
#include "core/config/PrivateConfig.h"
#include "core/db/AccountOutboxRepository.h"
#include "core/db/AccountRepository.h"
#include "core/db/CollectionRepository.h"
#include "core/db/FollowedArtistRepository.h"
#include "core/db/FoundDetailsRepository.h"
#include "core/db/PodcastRepository.h"
#include "core/db/SavedStationRepository.h"
#include "core/db/GroupQueries.h"
#include "core/db/Database.h"
#include "core/db/DatabaseReader.h"
#include "core/app/StallWatch.h"
#include "core/db/LibraryQueries.h"
#include "core/db/TrackRepository.h"
#include "core/library/ArtworkCache.h"
#include "app/CloseToTrayController.h"
#include "app/WindowPlacementKeeper.h"
#include "core/app/AppDataReset.h"
#include "core/app/UserDataCleanup.h"
#include "core/library/ArtistFollowService.h"
#include "core/library/CollectionActions.h"
#include "core/library/HomeMixService.h"
#include "core/decoding/SoundFileLoudnessReader.h"
#include "core/decoding/SoundFileTagReader.h"
#include "core/downloads/DownloadArtworkKeeper.h"
#include "core/downloads/DownloadExtrasService.h"
#include "core/downloads/DownloadLibraryIndex.h"
#include "core/downloads/DownloadManager.h"
#include "core/downloads/HttpDownloadFetcher.h"
#include "core/library/LibraryScanner.h"
#include "core/library/LinkImportService.h"
#include "core/library/MissingDetailsFinder.h"
#include "core/library/MissingFiles.h"
#include "core/library/SavedAlbums.h"
#include "core/lyrics/LyricsService.h"
#include "core/library/TrackActions.h"
#include "core/library/UserDataOperationGate.h"
#include "core/mode/ModeService.h"
#include "core/net/HttpClient.h"
#include "core/playback/AccountSongPreparer.h"
#include "core/playback/AccountTrackSourceResolver.h"
#include "core/playback/AutoplayService.h"
#include "core/playback/MediaControlsBridge.h"
#include "core/playback/PlaybackClock.h"
#include "core/playback/EvenVolume.h"
#include "core/playback/PodcastSpeed.h"
#include "core/playback/HttpStreamDownloader.h"
#include "core/playback/PlaybackStatePersistence.h"
#include "core/playback/SongLoudnessFinder.h"
#include "core/playback/PlayerAutoplayQueue.h"
#include "core/addon/AddonBroadcasts.h"
#include "core/addon/AddonClient.h"
#include "core/addon/AddonHomeRows.h"
#include "core/addon/AddonList.h"
#include "core/addon/AddonLyricsFinder.h"
#include "core/addon/AddonManifests.h"
#include "core/addon/AddonPages.h"
#include "core/addon/AddonRadio.h"
#include "core/addon/AddonSearch.h"
#include "core/addon/AddonStatusCheck.h"
#include "core/addon/AddonTrackSourceResolver.h"
#include "core/addon/HomeLists.h"
#include "core/addon/PersonalRows.h"
#include "core/addon/SongSkipper.h"
#include "core/playback/PlaybackSourceRouter.h"
#include "core/playback/PlayerController.h"
#include "core/podcasts/EpisodePlaces.h"
#include "core/podcasts/FollowedPodcasts.h"
#include "core/podcasts/NewEpisodes.h"
#include "core/podcasts/PodcastAccountSync.h"
#include "core/presence/PresenceService.h"
#include "core/cast/CastController.h"
#include "core/connect/ConnectClient.h"
#include "core/connect/ConnectSync.h"
#include "core/account/HistoryImportService.h"
#include "ui/addons/AddonsViewModel.h"
#include "ui/settings/EqualizerViewModel.h"
#include "ui/settings/HistoryImportViewModel.h"
#include "platform/windows/WindowsDnsServiceBrowser.h"
#include "ui/cast/CastViewModel.h"
#include "ui/motion/CoverFlight.h"
#include "ui/motion/PageCascade.h"
#include "ui/motion/MotionEffects.h"
#include "ui/theme/Motion.h"
#include "ui/navigation/FocusPlace.h"
#include "core/playback/TrackSourceResolver.h"
#include "core/melometa/HomeCountry.h"
#include "core/melometa/ListsAddress.h"
#include "core/melometa/ListsDownload.h"
#include "core/melometa/MelometaSource.h"
#include "core/radiometa/BroadcastsWithRadiometa.h"
#include "core/radiometa/RadiometaSource.h"
#include "core/radiometa/StationList.h"
#include "core/radiometa/StationOwner.h"
#include "core/remote/ArtworkDiskCache.h"
#include "core/remote/ArtworkService.h"
#include "core/catalog/CatalogDetailParser.h"
#include "core/remote/RemoteMusicService.h"
#include "core/library/RecentSearches.h"
#include "core/settings/SettingsStore.h"
#include "core/stations/SavedStations.h"
#include "platform/windows/WindowsAudioPlayer.h"
#include "platform/windows/WindowsCredentialStore.h"
#include "platform/windows/WindowsExternalLinks.h"
#include "platform/windows/WindowsFolderPicker.h"
#include "platform/windows/WindowsLoudnessReader.h"
#include "platform/windows/WindowsMediaControls.h"
#include "platform/windows/WindowsNetworkStatus.h"
#include "platform/windows/WindowsAudioOutputs.h"
#include "platform/windows/WindowsPowerStatus.h"
#include "platform/windows/WindowsActivationRequests.h"
#include "platform/windows/WindowsTray.h"
#include "platform/windows/WindowsReducedMotion.h"
#include "platform/windows/WindowsTagReader.h"
#include "platform/windows/WindowsWindowChrome.h"
#include "ui/navigation/Navigator.h"
#include "ui/player/AmbientAccentSampler.h"
#include "ui/player/FullscreenPlayerViewModel.h"
#include "ui/player/PlaybackNoticeToasts.h"
#include "ui/player/PlayHistoryViewModel.h"
#include "ui/player/PlayerBarViewModel.h"
#include "ui/player/PodcastSpeedViewModel.h"
#include "ui/player/QueueRailViewModel.h"
#include "ui/home/HomeViewModel.h"
#include "ui/home/WorldPagesViewModel.h"
#include "platform/windows/WindowsWindowPlacement.h"
#include "ui/search/SearchSource.h"
#include "ui/search/SearchBoxViewModel.h"
#include "ui/search/SearchSuggester.h"
#include "ui/search/SearchViewModel.h"
#include "ui/library/AccountArtistsViewModel.h"
#include "ui/broadcasts/PodcastMenu.h"
#include "ui/broadcasts/PodcastTopicViewModel.h"
#include "ui/broadcasts/PodcastViewModel.h"
#include "ui/broadcasts/PodcastsViewModel.h"
#include "ui/broadcasts/LiveRadioViewModel.h"
#include "ui/broadcasts/StationsViewModel.h"
#include "ui/catalog/CatalogArtistViewModel.h"
#include "ui/downloads/OfflineArtistPhotos.h"
#include "ui/downloads/OfflineViewModel.h"
#include "ui/settings/AudioOutputViewModel.h"
#include "ui/player/LyricsNotesViewModel.h"
#include "ui/player/LyricsViewModel.h"
#include "ui/share/ShareController.h"
#include "ui/catalog/CatalogItemMenu.h"
#include "ui/catalog/AlbumLinkOpener.h"
#include "ui/catalog/CatalogPageViewModel.h"
#include "ui/settings/RegionLanguagesViewModel.h"
#include "ui/shell/ConnectivityViewModel.h"
#include "ui/welcome/WelcomeViewModel.h"
#include "ui/library/CollectionEditor.h"
#include "ui/catalog/MoreByArtist.h"
#include "ui/catalog/MoreLikeThis.h"
#include "ui/library/CollectionViewModel.h"
#include "ui/library/LibraryViewModel.h"
#include "ui/library/LibraryArtistViewModel.h"
#include "ui/library/LocalArtistViewModel.h"
#include "ui/library/MissingFilesViewModel.h"
#include "ui/settings/DataPrivacyViewModel.h"
#include "ui/settings/DataSettingsViewModel.h"
#include "ui/settings/LibrarySettingsViewModel.h"
#include "ui/tracks/TrackMenuController.h"
#include "ui/settings/AppLanguageViewModel.h"
#include "ui/settings/SettingsAboutViewModel.h"
#include "ui/settings/SettingsViewModel.h"
#include "ui/settings/SourceModeViewModel.h"
#include "ui/shell/AppRoot.h"
#include "ui/shell/ProfileViewModel.h"
#include "ui/shell/ShellLayoutViewModel.h"
#include "ui/shell/SidebarViewModel.h"
#include "ui/shell/WindowChromeViewModel.h"
#include "ui/theme/Theme.h"
#include "ui/theme/ThemeSettingsBinding.h"
#include "ui/toasts/ToastQueue.h"

class QQmlApplicationEngine;
class QWindow;
class QQmlEngine;

namespace lmp::app {

// Builds every platform object, service and shell view model once, in
// dependency order (the member order below), and destroys them in reverse
// order. Nothing else in the application constructs services. Create it
// after the application object and before the QML engine; destroy the
// engine first.
//
// Threads: every service here lives on the GUI thread. The database has one
// owner thread, and for now that is the GUI thread: the player controller
// and the playback state write a few small rows (history, resume points)
// through the repositories there. Services do their file work on their own
// workers.
class CompositionRoot {
public:
    // The application's exit code that asks main to start it again.
    static constexpr int RestartExitCode = 1000;

    CompositionRoot();
    // Shuts the playback services down (saving the playback state) before
    // anything is destroyed.
    ~CompositionRoot();

    CompositionRoot(const CompositionRoot&) = delete;
    CompositionRoot& operator=(const CompositionRoot&) = delete;

    // Connects the engine's singletons to the services behind them. Call
    // once, after the engine exists and before QML is loaded.
    void attachEngine(QQmlEngine& engine);

    // Chooses how the main window draws, before it is created: on a surface
    // Windows can see through when the saved window background is Mica or
    // Acrylic, else the default opaque one.
    void prepareWindowSurface();
    // Takes over the frame of the main window the engine loaded, then shows
    // it. Returns false when there is no window to show.
    [[nodiscard]] bool showMainWindow(QQmlApplicationEngine& engine);
    // Follows a link another app opened (core/links/AlbumLink.h).
    void openLink(const QString& link);

    // Opens the welcome flow for review (the Debug build's --show-welcome).
    void showWelcomeForReview();
    // Opens Browse and searches for `query` (the Debug build's --search).
    void showSearchForReview(const QString& query);
    // For reviewing a page: "library", "settings", "offline", "charts", "shelf" (New Albums)
    // "artist" (a catalogue artist page), "connect" (the Connect panel)
    // or "signin" (the sign-in gate), "library-" and a tab's name,
    // "settings-" and a topic's name, "queue"
    // (Up Next), "history", "lyrics", "song-queue" and "song-lyrics" (the same while the
    // library's first songs play, muted), "player" (the full-screen player), "new-playlist" (a dialog),
    // "station" (one plays, muted) or "saved-stations", also with "-player"
    // (others are ignored).
    void showViewForReview(const QString& view);

private:
    // On the surface prepareWindowSurface chose.
    void createNativeWindow(QWindow& window) const;
    // A release's page from Melometa, a playback addon or the account service.
    [[nodiscard]] QFuture<core::Result<core::catalog::Detail>>
    providerAlbumDetail(const core::account::LibraryArtistIdentity& identity, const QString& artist);
    // The account library as the home model reads it, in Account mode only.
    // One change brings several readers here, so the last answer is kept until
    // the database changes.
    [[nodiscard]] std::optional<core::home::HomeLibrary> accountHomeLibrary();
    // A call in the signed-in account's name; its body, or the failure. A
    // rejected session signs out (when it is still the current one).
    [[nodiscard]] QFuture<core::Result<QByteArray>> sendAccount(core::net::HttpMethod method, const QString& pathAndQuery,
                                                                const QByteArray& jsonBody = {});

public:

private:
    // Keeps Melometa's lists up to date, and has the views show new ones.
    // Whether songs, pages and Home come from the user's addons.
    [[nodiscard]] bool usesAddons() const;
    // Who has podcasts, and stations of its own: the addons or the account's server.
    [[nodiscard]] core::catalog::BroadcastSource& broadcastSource();
    // How the podcast's page and its card's menu get its episodes.
    [[nodiscard]] ui::PodcastEpisodes::Reader podcastReader();
    // Whose followed podcasts and places these are: an account's id, or empty for the addons'.
    [[nodiscard]] QString podcastAccount() const;
    void startPodcasts();
    // Whose podcasts and stations show first; empty for the whole world.
    [[nodiscard]] QString broadcastCountry() const;
    // Leaves the full-screen player for the search page.
    void searchFor(const QString& words);
    void playSongForReview(ui::ShellLayoutViewModel::Panel panel);
    void playStationForReview(bool isSaved, bool isFullscreen);
    // Library lists the downloads while it is kept on this PC. Offline stays
    // then only where songs can still be downloaded.
    // Which main views the music source offers.
    void followShownViews();
    // Who gives the live radio stations now, the last one asked last.
    [[nodiscard]] QStringList stationSources() const;
    // The page asks the new ones, and a station nobody plays any more stops.
    void followStationSources();
    void startListsDownload();
    // Every view that shows the library reads it again.
    void refreshLibraryViews();
    // The same, or only the Home mixes, once at the next turn of the event
    // loop: a confirmed session announces the mode and the account, and a
    // sync the library, one after another, and each used to rebuild them.
    void refreshLibraryViewsSoon();
    // After a change of music source: forgets the pages and results of the
    // old one, and takes songs that cannot play any more out of the player.
    void leaveOldSource();
    // Tells one music source from another in the recent searches.
    [[nodiscard]] QString sourceName() const;
    // Takes the songs nothing can play now out of the queue, and says so.
    void removeUnplayableSongs();
    void refreshMixesSoon();
    void runDueViewRefresh();

    std::unique_ptr<platform::windows::WindowsReducedMotion> m_reducedMotion;
    platform::windows::WindowsWindowChrome m_windowChrome;
    // A second launch asking this copy to show its window.
    platform::windows::WindowsActivationRequests m_activationRequests;

    core::AppPaths m_paths;
    core::SettingsStore m_settings;
    core::db::Database m_database;
    // Set right after m_database is built: whether it opened. Without it the
    // app runs on and plays, but nothing reaches the history.
    bool m_databaseOpen = false;
    // Library reads off the GUI thread, on one worker with its own read-only
    // connection; made once the schema exists, shut down before the database.
    core::db::DatabaseReader m_reader;
    // Logs GUI event-loop stalls to lmp.perf; exists only while that
    // category is on at start.
    std::unique_ptr<core::StallWatcher> m_stallWatcher;
    core::db::TrackRepository m_tracks;
    // The cached account library (songs, playlists, sync bookkeeping).
    core::db::AccountRepository m_accounts;
    core::db::LibraryQueries m_library;
    core::db::CollectionRepository m_collections;
    core::db::GroupQueries m_groups;
    core::UserDataOperationGate m_userDataGate;
    // The music folder scan: tags and system thumbnails, the cover cache, the scanner.
    platform::windows::WindowsTagReader m_systemTagReader;
    core::decoding::SoundFileTagReader m_tagReader;
    core::ArtworkCache m_artworkCache;
    core::LibraryScanner m_scanner;
    // The music source: the account session (restored at launch) and the mode
    // that chooses between it, the addons and this PC.
    platform::windows::WindowsExternalLinks m_externalLinks;
    platform::windows::WindowsCredentialStore m_credentials;
    // The credentials as the app uses them: under their own names in a
    // developer run on another data folder, so it never touches the real ones.
    core::account::ScopedCredentialStore m_scopedCredentials;
    core::account::SecretStore m_secrets;
    core::net::HttpClient m_http;
    core::PrivateConfig m_privateConfig;
    core::account::AccountClient m_accountClient;
    core::account::AccountSessionService m_session;
    core::mode::ModeService m_mode;
    // The account server the app signs in to: built in, or chosen by address.
    core::account::AccountServerChoice m_accountServerChoice;
    // The account service's catalogue calls, and the one way to its music.
    core::catalog::CatalogClient m_catalogClient;
    core::remote::RemoteMusicService m_remote;
    platform::windows::WindowsAudioPlayer m_audio;
    // Bound to the main window once it exists (showMainWindow).
    platform::windows::WindowsMediaControls m_mediaControls;
    // Where each song's audio comes from: files on this PC, or the account
    // service for remote songs in Account mode.
    platform::windows::WindowsNetworkStatus m_network;
    core::LocalFileSourceResolver m_localResolver;
    core::AccountTrackSourceResolver m_accountResolver;
    // Fetches a song that streams, to find out how loud it is.
    core::HttpStreamDownloader m_streamDownloader;
    // Addons mode: the user's playback addons.
    core::addon::AddonClient m_addonClient;
    core::addon::AddonList m_addonList;
    core::addon::AddonStatusCheck m_addonStatus;
    core::addon::AddonTrackSourceResolver m_addonResolver;
    // Live radio from a free public directory.
    core::radiometa::RadiometaSource m_radiometa;
    core::PlaybackSourceRouter m_resolver;
    // Offline downloads: their state file, transfers and the rules.
    platform::windows::WindowsPowerStatus m_power;
    core::HttpDownloadFetcher m_downloadFetcher;
    core::DownloadManager m_downloads;
    QTimer m_downloadRules;
    core::SystemPlaybackClock m_clock;
    core::PlayerController m_player;
    // Podcasts: where the listener stopped in the episodes, and what they follow.
    core::db::PodcastRepository m_podcastRepository;
    core::podcasts::EpisodePlaces m_episodePlaces;
    core::podcasts::FollowedPodcasts m_followedPodcasts;
    core::PlaybackStatePersistence m_persistence;
    core::addon::AddonSongPreparer m_addonPreparer;
    core::AccountSongPreparer m_accountPreparer;
    core::addon::AddonManifests m_addonManifests;
    core::addon::AddonHomeRows m_addonHomeRows;
    core::MediaControlsBridge m_mediaBridge;
    // Pictures on disk between runs; before the service that posts to it.
    core::remote::ArtworkDiskCache m_pictureDisk;
    // Cover pictures from the network (the account relay in Account mode).
    core::remote::ArtworkService m_artwork;
    // Downloaded songs' covers and their artists' photos, kept on disk.
    core::DownloadArtworkKeeper m_downloadArtwork;
    // The account library on this PC: changes queued here, the sync that
    // sends them and brings the library down, and when it runs.
    core::db::AccountOutboxRepository m_outbox;
    core::account::MusicSyncService m_sync;
    core::account::AccountSyncScheduler m_syncScheduler;
    // Signing out: a last sync, the service's logout, then the account's
    // data here (finished at the next launch if it could not be then).
    core::account::AccountDataLifecycleService m_signOut;
    // What the user changes in the account library from this PC.
    core::account::AccountLibraryEditor m_accountEditor;
    // Followed artists: on the account in Account mode, on this PC otherwise.
    core::db::FollowedArtistRepository m_followedArtists;
    core::ArtistFollowService m_artistFollows;
    // Melometa: music found in free public databases.
    // Where its lists are published; empty while they are not.
    const QUrl m_listsAddress;
    core::melometa::HomeCountry m_homeCountry;
    core::melometa::MelometaSource m_melometa;
    // What the user's addons find comes before Melometa's and Radiometa's.
    core::addon::AddonBroadcasts m_addonBroadcasts;
    // For the Live radio page, and for the stations in a search.
    core::radiometa::BroadcastsWithRadiometa m_broadcasts;
    // As followStationSources() last saw them.
    QStringList m_stationSources;
    core::addon::AddonSearch m_addonSearch;
    // For what is being typed.
    core::addon::AddonSearch m_typingAddonSearch;
    core::addon::AddonPages m_addonPages;
    core::podcasts::NewEpisodes m_newEpisodes;
    // The followed podcasts and the places on the account.
    core::podcasts::PodcastAccountSync m_podcastSync;
    core::addon::HomeLists m_homeLists;
    core::addon::AddonRadio m_addonRadio;
    core::addon::PersonalRows m_personalRows;
    core::addon::SongSkipper m_songSkipper;
    platform::windows::WindowsLoudnessReader m_systemLoudnessReader;
    core::decoding::SoundFileLoudnessReader m_loudnessReader{m_systemLoudnessReader};
    core::SongLoudnessFinder m_loudnessFinder;
    core::EvenVolume m_evenVolume;
    core::PodcastSpeed m_podcastSpeed;
    core::addon::AddonLyricsFinder m_addonLyrics;
    core::melometa::ListsDownload m_listsDownload;
    // Covers and album names for music files that lack them, from Melometa.
    core::db::FoundDetailsRepository m_foundDetails;
    core::MissingDetailsFinder m_missingDetails;
    // The account service's catalogue: the cache over its calls.
    core::catalog::CatalogService m_catalog;
    core::home::ServedWorld m_servedWorld;
    platform::windows::WindowsFolderPicker m_folderPicker;
    // The radio stations the listener keeps.
    core::db::SavedStationRepository m_savedStationRows;
    core::stations::SavedStations m_savedStations;
    // Songs whose files went away while the player is open.
    core::MissingFiles m_missingFiles;
    // What a song's menu and buttons do.
    core::TrackActions m_trackActions;
    // Making, renaming and deleting the user's playlists and albums.
    core::CollectionActions m_collectionActions;
    // Today's generated mixes (Home, Library, mix pages).
    std::optional<core::home::HomeLibrary> m_homeLibrary;
    QString m_homeLibraryOwner;
    qint64 m_homeLibraryChanges = -1;
    core::HomeMixService m_homeMixes;
    // The live link to the account's other devices (Account mode), and the
    // player's side of it: reports, remote commands, remote mode.
    core::connect::ConnectClient m_connectClient;
    core::connect::ConnectSync m_connectSync;

    ui::WindowChromeViewModel m_windowChromeViewModel;
    ui::Navigator m_navigator;
    ui::ShellLayoutViewModel m_layout;
    ui::SidebarViewModel m_sidebar;
    ui::ToastQueue m_toasts;
    ui::PlayerBarViewModel m_playerBar;
    // Tells the user when a remote song cannot play.
    ui::PlaybackNoticeToasts m_playbackNotices;
    ui::MissingFilesViewModel m_missingFilesView;
    ui::FullscreenPlayerViewModel m_fullscreen;
    ui::QueueRailViewModel m_queueRail;
    ui::AmbientAccentSampler m_ambient;
    ui::ThemeSettingsBinding m_themeBinding;
    ui::SettingsViewModel m_settingsViewModel;
    ui::AppLanguageViewModel m_appLanguage;
    ui::SettingsAboutViewModel m_settingsAbout;
    ui::SourceModeViewModel m_source;
    ui::AddonsViewModel m_addons;
    ui::ProfileViewModel m_profile;
    ui::LibrarySettingsViewModel m_librarySettings;
    ui::TrackMenuController m_trackMenu;
    ui::PlayHistoryViewModel m_playHistory;
    ui::LibraryViewModel m_libraryPage;
    // Both shared by the pages of saved and of online albums.
    ui::MoreByArtist m_moreByArtist;
    ui::MoreLikeThis m_moreLikeThis;
    ui::CollectionViewModel m_collectionPage;
    ui::LocalArtistViewModel m_artistPage;
    ui::LibraryArtistViewModel m_libraryArtist;
    // The Artists tab in Account mode: the account service's artist list.
    ui::AccountArtistsViewModel m_accountArtists;
    // The welcome flow a new account sees once.
    ui::WelcomeViewModel m_welcome;
    // The offline banner.
    ui::ConnectivityViewModel m_connectivity;
    // Settings: the music region and recommendation languages.
    ui::RegionLanguagesViewModel m_regionLanguages;
    // The catalogue's album, playlist, chart and shelf pages, and its artists.
    ui::CatalogPageViewModel m_catalogPage;
    ui::AlbumLinkOpener m_albumLinks;
    ui::CatalogArtistViewModel m_catalogArtist;
    // Lyrics of the playing song, asked for in the account's scope.
    core::lyrics::LyricsService m_lyricsService;
    // Each download's cover, lyrics and names: kept once fetched, then
    // written into its file.
    core::downloads::PendingExtrasStore m_pendingExtras;
    core::downloads::DownloadExtrasService m_downloadExtras;
    // The downloads as songs of this PC, for Library while the source is
    // this PC.
    core::downloads::DownloadLibraryIndex m_downloadIndex;
    // Autoplay's top-up and "Start mix", over the player's queue.
    core::PlayerAutoplayQueue m_autoplayQueue;
    core::AutoplayService m_autoplay;
    // Albums and playlists imported from a provider link.
    core::LinkImportService m_linkImport;
    // Albums found through Melometa, saved in the library on this PC.
    core::SavedAlbums m_savedAlbums;
    ui::LyricsViewModel m_lyrics;
    ui::LyricsNotesViewModel m_lyricsNotes;
    // The Offline page and the download controls.
    // The Offline page's artist photos, remembered on this PC.
    ui::OfflineArtistPhotos m_offlineArtistPhotos;
    ui::OfflineViewModel m_offline;
    // The output device choice.
    platform::windows::WindowsAudioOutputs m_audioOutputs;
    ui::AudioOutputViewModel m_audioOutput;
    // Share links for songs, lists and artists (Account mode).
    ui::ShareController m_share;
    ui::CollectionEditor m_collectionEditor;
    ui::CatalogItemMenu m_catalogItemMenu;
    ui::HomeViewModel m_home;
    ui::WorldPagesViewModel m_worldPages;
    ui::PodcastsViewModel m_podcasts;
    ui::PodcastTopicViewModel m_podcastTopic;
    ui::PodcastViewModel m_podcast;
    ui::PodcastMenu m_podcastMenu;
    ui::PodcastSpeedViewModel m_podcastSpeedView;
    ui::StationsViewModel m_stations;
    ui::LiveRadioViewModel m_liveRadio;
    // Browse, its search box and the results.
    core::RecentSearches m_recentSearches;
    ui::LocalSearchSource m_localSearch;
    ui::LocalSearchSource m_typingLibrarySearch;
    ui::SearchViewModel m_search;
    ui::SearchSuggester m_searchSuggester;
    ui::SearchBoxViewModel m_searchBox;
    // "Delete all data" and the Data card.
    core::UserDataCleanup m_cleanup;
    ui::DataSettingsViewModel m_dataSettings;
    // Settings' Data and privacy: clearing the account's history, and
    // resetting the app's data on this PC.
    core::AppDataReset m_appDataReset;
    ui::DataPrivacyViewModel m_dataPrivacy;
    // The main window's size and place between runs.
    platform::windows::WindowsWindowPlacement m_windowPlacement;
    WindowPlacementKeeper m_placementKeeper;
    // Closing the window to the tray, and the tray icon's menu.
    platform::windows::WindowsTray m_tray;
    CloseToTrayController m_closeToTray;
    // Discord rich presence (off unless the build has a client id and the
    // listener turned it on).
    core::presence::PresenceService m_presence;
    // Casting to devices on the network, and the player bar's devices menu.
    platform::windows::WindowsDnsServiceBrowser m_dnsBrowser;
    core::cast::CastController m_cast;
    ui::CastViewModel m_castViewModel;
    // The cover flight from a card to the page it opens.
    ui::CoverFlight m_coverFlight;
    // Cards and rows arriving one after another when a page opens.
    ui::PageCascade m_pageCascade;
    // The queue arc, heart burst and save motion.
    ui::MotionEffects m_effects;
    // The engine's Motion singleton (owned by the engine), told when the
    // window is minimised or hidden.
    QPointer<ui::Motion> m_motion;
    // Back gives the control that had keyboard focus its focus again.
    ui::FocusPlace m_focusPlace;
    // Settings > Sound (shown, inert) and the one-time history import offer.
    ui::EqualizerViewModel m_equalizer;
    core::account::HistoryImportService m_historyImport;
    ui::HistoryImportViewModel m_historyImportViewModel;
    // Updates the presence from the player.
    void updatePresence();
    // When playback last stopped playing a song (Unix seconds), 0 while it
    // plays; and the timer that looks again when a pause runs out its delay
    // or a sharing pause ends.
    qint64 m_presencePausedSince = 0;
    QTimer m_presenceVisibilityTimer;
    // refreshLibraryViewsSoon and refreshMixesSoon: what is due, and the
    // zero-delay timer that runs it.
    QTimer m_viewRefreshSoon;
    bool m_libraryViewsDue = false;
    bool m_mixesDue = false;
    ui::AppRoot m_appRoot;
    QPointer<ui::Theme> m_theme; // owned by the QML engine
};

} // namespace lmp::app
