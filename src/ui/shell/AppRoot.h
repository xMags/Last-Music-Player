#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include "core/mode/Capabilities.h"
#include "ui/addons/AddonsViewModel.h"
#include "ui/broadcasts/PodcastMenu.h"
#include "ui/broadcasts/PodcastTopicViewModel.h"
#include "ui/broadcasts/PodcastViewModel.h"
#include "ui/broadcasts/PodcastsViewModel.h"
#include "ui/broadcasts/LiveRadioViewModel.h"
#include "ui/broadcasts/StationsViewModel.h"
#include "ui/navigation/Navigator.h"
#include "ui/shell/ProfileViewModel.h"
#include "ui/shell/ShellLayoutViewModel.h"
#include "ui/shell/SidebarViewModel.h"
#include "ui/player/FullscreenPlayerViewModel.h"
#include "ui/player/PlayHistoryViewModel.h"
#include "ui/player/PlayerBarViewModel.h"
#include "ui/player/PodcastSpeedViewModel.h"
#include "ui/player/QueueRailViewModel.h"
#include "ui/home/HomeViewModel.h"
#include "ui/home/WorldPagesViewModel.h"
#include "ui/search/SearchBoxViewModel.h"
#include "ui/search/SearchViewModel.h"
#include "ui/library/CollectionEditor.h"
#include "ui/library/CollectionViewModel.h"
#include "ui/library/LibraryViewModel.h"
#include "ui/library/LibraryArtistViewModel.h"
#include "ui/library/LocalArtistViewModel.h"
#include "ui/library/MissingFilesViewModel.h"
#include "ui/library/AccountArtistsViewModel.h"
#include "ui/settings/DataPrivacyViewModel.h"
#include "ui/settings/DataSettingsViewModel.h"
#include "ui/catalog/CatalogArtistViewModel.h"
#include "ui/downloads/OfflineViewModel.h"
#include "ui/settings/AppLanguageViewModel.h"
#include "ui/settings/AudioOutputViewModel.h"
#include "ui/cast/CastViewModel.h"
#include "ui/motion/CoverFlight.h"
#include "ui/navigation/FocusPlace.h"
#include "ui/motion/MotionEffects.h"
#include "ui/motion/PageCascade.h"
#include "ui/settings/EqualizerViewModel.h"
#include "ui/settings/HistoryImportViewModel.h"
#include "ui/player/LyricsNotesViewModel.h"
#include "ui/player/LyricsViewModel.h"
#include "ui/share/ShareController.h"
#include "ui/catalog/CatalogItemMenu.h"
#include "ui/catalog/CatalogPageViewModel.h"
#include "ui/settings/RegionLanguagesViewModel.h"
#include "ui/shell/ConnectivityViewModel.h"
#include "ui/welcome/WelcomeViewModel.h"
#include "ui/tracks/TrackMenuController.h"
#include "ui/settings/LibrarySettingsViewModel.h"
#include "ui/settings/SettingsAboutViewModel.h"
#include "ui/settings/SettingsViewModel.h"
#include "ui/settings/SourceModeViewModel.h"
#include "ui/shell/WindowChromeViewModel.h"
#include "ui/toasts/ToastQueue.h"

class QJSEngine;
class QQmlEngine;

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::ui {

// What the user can do now, for QML: `App.capabilities.searchOnline` and so on.
struct CapabilitiesForeign {
    Q_GADGET
    QML_FOREIGN(lmp::core::mode::Capabilities)
    QML_VALUE_TYPE(capabilities)
};

// The `App` singleton: the shell-level view models for QML. The composition
// root creates the one instance and keeps ownership; QML receives it through
// create(). The pointer kept for create() is the only static state allowed in
// the project.
class AppRoot : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(App)
    QML_SINGLETON

    Q_PROPERTY(QString version READ version CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::WindowChromeViewModel* windowChrome READ windowChrome CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::Navigator* navigator READ navigator CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::ShellLayoutViewModel* layout READ layout CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::SidebarViewModel* sidebar READ sidebar CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::PlayerBarViewModel* playerBar READ playerBar CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::FullscreenPlayerViewModel* fullscreen READ fullscreen CONSTANT FINAL)
    // The Up Next list, in the queue rail and the full-screen player.
    Q_PROPERTY(lmp::ui::QueueRailViewModel* queueRail READ queueRail CONSTANT FINAL)
    // The songs played, in the side panel.
    Q_PROPERTY(lmp::ui::PlayHistoryViewModel* history READ history CONSTANT FINAL)
    // The short messages above the player bar.
    Q_PROPERTY(lmp::ui::ToastQueue* toasts READ toasts CONSTANT FINAL)
    // The preference rows and the About card of Settings.
    Q_PROPERTY(lmp::ui::SettingsViewModel* settings READ settings CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::AppLanguageViewModel* language READ language CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::AddonsViewModel* addons READ addons CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::SettingsAboutViewModel* settingsAbout READ settingsAbout CONSTANT FINAL)
    // The music source cards, account block and sign-in.
    Q_PROPERTY(lmp::ui::SourceModeViewModel* source READ source CONSTANT FINAL)
    // Who the app presents: the sidebar's profile card and its menu.
    Q_PROPERTY(lmp::ui::ProfileViewModel* profile READ profile CONSTANT FINAL)
    // The Library card of Settings: music folder, scan and formats.
    Q_PROPERTY(lmp::ui::LibrarySettingsViewModel* librarySettings READ librarySettings CONSTANT FINAL)
    // The Library page.
    Q_PROPERTY(lmp::ui::LibraryViewModel* library READ library CONSTANT FINAL)
    // The song menu every page shares.
    Q_PROPERTY(lmp::ui::TrackMenuController* trackMenu READ trackMenu CONSTANT FINAL)
    // The album, genre and playlist pages, and the local artist page.
    Q_PROPERTY(lmp::ui::CollectionViewModel* collection READ collection CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::LocalArtistViewModel* localArtist READ localArtist CONSTANT FINAL)
    // The artist chosen on Library's Artists page.
    Q_PROPERTY(lmp::ui::LibraryArtistViewModel* libraryArtist READ libraryArtist CONSTANT FINAL)
    // New, rename and delete for playlists and albums, with their dialogs.
    Q_PROPERTY(lmp::ui::CollectionEditor* collections READ collections CONSTANT FINAL)
    // Home in its offline form.
    Q_PROPERTY(lmp::ui::HomeViewModel* home READ home CONSTANT FINAL)
    // Melometa's countries.
    Q_PROPERTY(lmp::ui::WorldPagesViewModel* world READ world CONSTANT FINAL)
    // What the user's addons offer besides songs.
    Q_PROPERTY(lmp::ui::PodcastsViewModel* podcasts READ podcasts CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::PodcastTopicViewModel* podcastTopic READ podcastTopic CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::PodcastViewModel* podcast READ podcast CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::PodcastMenu* podcastMenu READ podcastMenu CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::PodcastSpeedViewModel* podcastSpeed READ podcastSpeed CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::StationsViewModel* stations READ stations CONSTANT FINAL)
    // What stands beside a radio station while it plays.
    Q_PROPERTY(lmp::ui::LiveRadioViewModel* liveRadio READ liveRadio CONSTANT FINAL)
    // Browse and search.
    Q_PROPERTY(lmp::ui::SearchViewModel* search READ search CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::SearchBoxViewModel* searchBox READ searchBox CONSTANT FINAL)
    // The Settings Data card.
    Q_PROPERTY(lmp::ui::DataSettingsViewModel* dataSettings READ dataSettings CONSTANT FINAL)
    // The Settings Data and privacy card (Account mode).
    Q_PROPERTY(lmp::ui::DataPrivacyViewModel* dataPrivacy READ dataPrivacy CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::AccountArtistsViewModel* accountArtists READ accountArtists CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::WelcomeViewModel* welcome READ welcome CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::ConnectivityViewModel* connectivity READ connectivity CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::RegionLanguagesViewModel* regionLanguages READ regionLanguages CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CatalogPageViewModel* catalogPage READ catalogPage CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CatalogArtistViewModel* catalogArtist READ catalogArtist CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::LyricsViewModel* lyrics READ lyrics CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::LyricsNotesViewModel* lyricsNotes READ lyricsNotes CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CatalogItemMenu* catalogItemMenu READ catalogItemMenu CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::OfflineViewModel* offline READ offline CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::MissingFilesViewModel* missingFiles READ missingFiles CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::AudioOutputViewModel* audioOutput READ audioOutput CONSTANT FINAL)
    // The build has a Discord client id, so presence can be offered.
    Q_PROPERTY(bool presenceAvailable READ presenceAvailable CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CastViewModel* cast READ cast CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CoverFlight* coverFlight READ coverFlight CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::PageCascade* cascade READ cascade CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::MotionEffects* effects READ effects CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::FocusPlace* focusPlace READ focusPlace CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::EqualizerViewModel* equalizer READ equalizer CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::HistoryImportViewModel* historyImport READ historyImport CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::ShareController* share READ share CONSTANT FINAL)
    // The current music source: "LocalOnly", "Account" or "Addons".
    Q_PROPERTY(QString sourceMode READ sourceMode NOTIFY sourceChanged FINAL)
    // What the current source lets the user do (core::mode::Capabilities).
    Q_PROPERTY(lmp::core::mode::Capabilities capabilities READ capabilities NOTIFY sourceChanged FINAL)
    // Started with --gallery: the design gallery shows instead of the shell.
    Q_PROPERTY(bool showGallery READ showGallery CONSTANT FINAL)

public:
    // The view models are owned by the composition root and outlive this.
    struct Parts {
        WindowChromeViewModel* windowChrome = nullptr;
        Navigator* navigator = nullptr;
        ShellLayoutViewModel* layout = nullptr;
        SidebarViewModel* sidebar = nullptr;
        PlayerBarViewModel* playerBar = nullptr;
        FullscreenPlayerViewModel* fullscreen = nullptr;
        QueueRailViewModel* queueRail = nullptr;
        PlayHistoryViewModel* history = nullptr;
        ToastQueue* toasts = nullptr;
        SettingsViewModel* settings = nullptr;
        AppLanguageViewModel* language = nullptr;
        SettingsAboutViewModel* settingsAbout = nullptr;
        AddonsViewModel* addons = nullptr;
        WorldPagesViewModel* world = nullptr;
        PodcastsViewModel* podcasts = nullptr;
        PodcastTopicViewModel* podcastTopic = nullptr;
        PodcastViewModel* podcast = nullptr;
        PodcastMenu* podcastMenu = nullptr;
        PodcastSpeedViewModel* podcastSpeed = nullptr;
        StationsViewModel* stations = nullptr;
        LiveRadioViewModel* liveRadio = nullptr;
        SourceModeViewModel* source = nullptr;
        ProfileViewModel* profile = nullptr;
        LibrarySettingsViewModel* librarySettings = nullptr;
        LibraryViewModel* library = nullptr;
        TrackMenuController* trackMenu = nullptr;
        CollectionViewModel* collection = nullptr;
        LocalArtistViewModel* localArtist = nullptr;
        LibraryArtistViewModel* libraryArtist = nullptr;
        CollectionEditor* collections = nullptr;
        HomeViewModel* home = nullptr;
        SearchViewModel* search = nullptr;
        SearchBoxViewModel* searchBox = nullptr;
        DataSettingsViewModel* dataSettings = nullptr;
        DataPrivacyViewModel* dataPrivacy = nullptr;
        AccountArtistsViewModel* accountArtists = nullptr;
        WelcomeViewModel* welcome = nullptr;
        ConnectivityViewModel* connectivity = nullptr;
        RegionLanguagesViewModel* regionLanguages = nullptr;
        CatalogPageViewModel* catalogPage = nullptr;
        CatalogArtistViewModel* catalogArtist = nullptr;
        LyricsViewModel* lyrics = nullptr;
        LyricsNotesViewModel* lyricsNotes = nullptr;
        CatalogItemMenu* catalogItemMenu = nullptr;
        OfflineViewModel* offline = nullptr;
        MissingFilesViewModel* missingFiles = nullptr;
        AudioOutputViewModel* audioOutput = nullptr;
        bool presenceAvailable = false;
        CastViewModel* cast = nullptr;
        CoverFlight* coverFlight = nullptr;
        PageCascade* cascade = nullptr;
        MotionEffects* effects = nullptr;
        FocusPlace* focusPlace = nullptr;
        EqualizerViewModel* equalizer = nullptr;
        HistoryImportViewModel* historyImport = nullptr;
        ShareController* share = nullptr;
        core::mode::ModeService* mode = nullptr;
        bool showGallery = false;
    };

    explicit AppRoot(Parts parts, QObject* parent = nullptr);
    ~AppRoot() override;

    AppRoot(const AppRoot&) = delete;
    AppRoot& operator=(const AppRoot&) = delete;

    [[nodiscard]] QString version() const;
    [[nodiscard]] WindowChromeViewModel* windowChrome() const { return m_parts.windowChrome; }
    [[nodiscard]] Navigator* navigator() const { return m_parts.navigator; }
    [[nodiscard]] ShellLayoutViewModel* layout() const { return m_parts.layout; }
    [[nodiscard]] SidebarViewModel* sidebar() const { return m_parts.sidebar; }
    [[nodiscard]] PlayerBarViewModel* playerBar() const { return m_parts.playerBar; }
    [[nodiscard]] FullscreenPlayerViewModel* fullscreen() const { return m_parts.fullscreen; }
    [[nodiscard]] QueueRailViewModel* queueRail() const { return m_parts.queueRail; }
    [[nodiscard]] PlayHistoryViewModel* history() const { return m_parts.history; }
    [[nodiscard]] ToastQueue* toasts() const { return m_parts.toasts; }
    [[nodiscard]] SettingsViewModel* settings() const { return m_parts.settings; }
    [[nodiscard]] AddonsViewModel* addons() const { return m_parts.addons; }
    [[nodiscard]] WorldPagesViewModel* world() const { return m_parts.world; }
    [[nodiscard]] PodcastsViewModel* podcasts() const { return m_parts.podcasts; }
    [[nodiscard]] PodcastTopicViewModel* podcastTopic() const { return m_parts.podcastTopic; }
    [[nodiscard]] PodcastViewModel* podcast() const { return m_parts.podcast; }
    [[nodiscard]] PodcastMenu* podcastMenu() const { return m_parts.podcastMenu; }
    [[nodiscard]] PodcastSpeedViewModel* podcastSpeed() const { return m_parts.podcastSpeed; }
    [[nodiscard]] StationsViewModel* stations() const { return m_parts.stations; }
    [[nodiscard]] LiveRadioViewModel* liveRadio() const { return m_parts.liveRadio; }
    [[nodiscard]] AppLanguageViewModel* language() const { return m_parts.language; }
    [[nodiscard]] SettingsAboutViewModel* settingsAbout() const { return m_parts.settingsAbout; }
    [[nodiscard]] SourceModeViewModel* source() const { return m_parts.source; }
    [[nodiscard]] ProfileViewModel* profile() const { return m_parts.profile; }
    [[nodiscard]] LibrarySettingsViewModel* librarySettings() const { return m_parts.librarySettings; }
    [[nodiscard]] LibraryViewModel* library() const { return m_parts.library; }
    [[nodiscard]] TrackMenuController* trackMenu() const { return m_parts.trackMenu; }
    [[nodiscard]] CollectionViewModel* collection() const { return m_parts.collection; }
    [[nodiscard]] LocalArtistViewModel* localArtist() const { return m_parts.localArtist; }
    [[nodiscard]] LibraryArtistViewModel* libraryArtist() const { return m_parts.libraryArtist; }
    [[nodiscard]] CollectionEditor* collections() const { return m_parts.collections; }
    [[nodiscard]] HomeViewModel* home() const { return m_parts.home; }
    [[nodiscard]] SearchViewModel* search() const { return m_parts.search; }
    [[nodiscard]] SearchBoxViewModel* searchBox() const { return m_parts.searchBox; }
    [[nodiscard]] DataSettingsViewModel* dataSettings() const { return m_parts.dataSettings; }
    [[nodiscard]] DataPrivacyViewModel* dataPrivacy() const { return m_parts.dataPrivacy; }
    [[nodiscard]] AccountArtistsViewModel* accountArtists() const { return m_parts.accountArtists; }
    [[nodiscard]] WelcomeViewModel* welcome() const { return m_parts.welcome; }
    [[nodiscard]] ConnectivityViewModel* connectivity() const { return m_parts.connectivity; }
    [[nodiscard]] RegionLanguagesViewModel* regionLanguages() const { return m_parts.regionLanguages; }
    [[nodiscard]] CatalogPageViewModel* catalogPage() const { return m_parts.catalogPage; }
    [[nodiscard]] CatalogArtistViewModel* catalogArtist() const { return m_parts.catalogArtist; }
    [[nodiscard]] LyricsViewModel* lyrics() const { return m_parts.lyrics; }
    [[nodiscard]] LyricsNotesViewModel* lyricsNotes() const { return m_parts.lyricsNotes; }
    [[nodiscard]] CatalogItemMenu* catalogItemMenu() const { return m_parts.catalogItemMenu; }
    [[nodiscard]] OfflineViewModel* offline() const { return m_parts.offline; }
    [[nodiscard]] MissingFilesViewModel* missingFiles() const { return m_parts.missingFiles; }
    [[nodiscard]] AudioOutputViewModel* audioOutput() const { return m_parts.audioOutput; }
    [[nodiscard]] bool presenceAvailable() const { return m_parts.presenceAvailable; }
    [[nodiscard]] CastViewModel* cast() const { return m_parts.cast; }
    [[nodiscard]] CoverFlight* coverFlight() const { return m_parts.coverFlight; }
    [[nodiscard]] PageCascade* cascade() const { return m_parts.cascade; }
    [[nodiscard]] MotionEffects* effects() const { return m_parts.effects; }
    [[nodiscard]] FocusPlace* focusPlace() const { return m_parts.focusPlace; }
    [[nodiscard]] EqualizerViewModel* equalizer() const { return m_parts.equalizer; }
    [[nodiscard]] HistoryImportViewModel* historyImport() const { return m_parts.historyImport; }
    [[nodiscard]] ShareController* share() const { return m_parts.share; }
    [[nodiscard]] QString sourceMode() const;
    [[nodiscard]] core::mode::Capabilities capabilities() const;
    [[nodiscard]] bool showGallery() const { return m_parts.showGallery; }

    // Called by the QML engine the first time QML uses `App`. Returns the
    // instance the composition root registered, with C++ ownership.
    static AppRoot* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);

    // The composition root registers the instance before loading any QML and
    // clears it before destroying it.
    static void registerInstance(AppRoot* instance);

signals:
    void sourceChanged();

private:
    Parts m_parts;
};

} // namespace lmp::ui
