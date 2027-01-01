#include "app/CompositionRoot.h"

#include "core/cast/CastTransport.h"
#include "core/connect/ConnectProtocol.h"
#include "core/connect/WebSocketConnectSocket.h"
#include "core/model/DisplayTitle.h"

#include "core/home/HomeModel.h"
#include "core/presence/PresenceCard.h"
#include "core/presence/PresenceProtocol.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/home/WorldHome.h"
#include "ui/images/PlaceholderArtImageProvider.h"

#include <QCoreApplication>
#include <QtConcurrentRun>
#include <QDate>
#include <QDateTime>

#include <chrono>
#include <QList>
#include <QLocale>
#include <QLoggingCategory>
#include <QObject>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QRandomGenerator>
#include <QString>
#include <QWindow>

#include <memory>
#include <QTimer>

#include <optional>
#include <utility>

#include "core/addon/AddonImport.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/app/AppIdentity.h"
#include "core/app/RetiredApiKey.h"
#include "core/async/Result.h"
#include "core/net/ArtworkUrl.h"
#include "core/settings/AppearanceSettings.h"
#include "core/settings/SettingKeys.h"
#include "core/playback/QueueEngine.h"
#include "platform/windows/WindowsAppIdentity.h"
#include "platform/windows/WindowsChineseReading.h"
#include "ui/images/ArtworkImageProvider.h"
#include "ui/player/CoverSource.h"
#include "ui/player/EmbeddedCoverImageProvider.h"
#include "ui/theme/FontLoader.h"
#include "ui/theme/Motion.h"

namespace lmp::app {

namespace {

// The system material the stored WindowBackdrop choice asks for.
lmp::platform::WindowBackdrop windowBackdropFor(const QString& stored)
{
    switch (lmp::core::settings::backdropChoiceFromStored(stored)) {
    case lmp::core::settings::BackdropChoice::Mica:
        return lmp::platform::WindowBackdrop::Mica;
    case lmp::core::settings::BackdropChoice::Acrylic:
        return lmp::platform::WindowBackdrop::Acrylic;
    case lmp::core::settings::BackdropChoice::Solid:
        break;
    }
    return lmp::platform::WindowBackdrop::None;
}

Q_LOGGING_CATEGORY(lcComposition, "lmp.app.composition")

// A finished download as the song its lyrics are asked for.
[[nodiscard]] core::Track downloadedSong(const core::DownloadItem& item)
{
    core::Track track;
    track.title = item.title;
    track.artist = item.artist;
    track.album = item.album;
    track.artworkUrl = item.artworkUrl;
    track.sourceKind = QStringLiteral("remote");
    track.sourceUrl = item.sourceUrl;
    track.sourceTag = item.provider;
    track.durationSeconds = item.durationSeconds;
    return track;
}

// Opens the library database on this (the GUI) thread, its owner. A failure
// is logged and the app runs on without it: songs still play, but plays and
// resume points are not stored, and the history stays empty.
bool openDatabase(core::db::Database& database)
{
    const core::Result<void> opened = database.initialize();
    if (!opened) {
        qCWarning(lcComposition) << "The library database did not open; running without history:"
                                 << opened.failure().detail;
        return false;
    }
    return true;
}

// Whether an account session is stored. A credential that cannot be read
// counts as stored, so an upgrading user is never shown the first-run page
// by a read error.
bool storedSessionExists(core::account::SecretStore& secrets)
{
    const core::Result<std::optional<QString>> session = secrets.readAccountSession();
    return !session || session.value().has_value();
}

// This PC's id on the device link: the saved one, or a new one saved now.
QString connectDeviceId(core::SettingsStore& settings)
{
    const QString saved = settings.string(core::settings::keys::ConnectDeviceId);
    if (core::connect::isValidDeviceId(saved)) {
        return saved;
    }
    const QString created = core::connect::newDeviceId();
    settings.setString(core::settings::keys::ConnectDeviceId, created);
    return created;
}

} // namespace

CompositionRoot::CompositionRoot()
    : m_paths(core::AppPaths::forCurrentUser())
    , m_settings(m_paths.settingsFile())
    , m_database(m_paths)
    , m_databaseOpen(openDatabase(m_database))
    , m_reader(std::make_unique<core::db::ThreadDatabaseReadRunner>(m_paths))
    , m_stallWatcher(core::StallWatcher::create())
    , m_tracks(m_database)
    , m_accounts(m_database)
    , m_library(m_database, &m_accounts)
    , m_collections(m_database)
    , m_groups(m_database)
    , m_tagReader(m_systemTagReader, m_systemTagReader)
    , m_artworkCache(m_paths.thumbsFolder(), &m_tagReader)
    , m_scanner({.tags = m_tagReader,
                 .artwork = m_artworkCache,
                 .tracks = m_tracks,
                 .library = m_library,
                 .settings = m_settings,
                 .gate = m_userDataGate})
    , m_externalLinks(m_paths.root())
    , m_scopedCredentials(m_credentials,
                          core::account::ScopedCredentialStore::suffixForDataRoot(
                              m_paths.root(), core::AppPaths::developerDataRoot()))
    , m_secrets(m_scopedCredentials)
    , m_privateConfig(core::PrivateConfig::fromBuild())
    , m_accountClient(m_http, m_privateConfig)
    , m_session({.client = m_accountClient,
                 .secrets = m_secrets,
                 .settings = m_settings,
                 .links = m_externalLinks,
                 .operationGate = m_userDataGate})
    , m_mode({.settings = m_settings,
              .session = m_session,
              .accounts = m_accounts})
    , m_accountServerChoice(
          {.client = m_accountClient, .session = m_session, .mode = m_mode, .settings = m_settings})
    // Asked only once a server is chosen, long after the country is made.
    , m_catalogClient(m_accountClient, [this]() { return m_homeCountry.wanted(); })
    , m_remote({.mode = m_mode,
                .session = m_session,
                .account = m_accountClient,
                .catalog = m_catalogClient})
    , m_accountResolver({.remote = m_remote,
                         .settings = m_settings,
                         .network = m_network,
                         .mediaTrust = [this]() { return m_accountClient.mediaTrust(); },
                         .now = {}})
    , m_addonClient(m_http)
    , m_addonList({.settings = m_settings, .secrets = m_secrets, .client = m_addonClient, .gate = m_userDataGate})
    , m_addonStatus({.addons = m_addonList, .client = m_addonClient})
    , m_addonResolver({.addons = m_addonList, .client = m_addonClient, .mode = m_mode, .tracks = m_tracks})
    , m_radiometa({.transport = m_http,
                   .userAgent = core::AppIdentity::publicUserAgent(),
                   .answersFolder = m_paths.pictureCacheFolder() + QStringLiteral("/radiometa")})
    , m_resolver(m_localResolver, m_accountResolver, m_addonResolver, m_radiometa, m_mode)
    , m_downloads({.settings = m_settings,
                   .gate = m_userDataGate,
                   .fetcher = m_downloadFetcher,
                   .stateFile = m_paths.downloadsFile(),
                   .defaultFolder = m_paths.offlineFolder(),
                   .resolve =
                       [this](const core::DownloadItem& item) {
                           const core::Track track = downloadedSong(item);
                           if (usesAddons()) {
                               return m_addonResolver.downloadUrl(track);
                           }
                           return m_resolver.refresh(track).then([](const core::Result<core::TrackSource>& source) -> core::Result<QUrl> {
                               if (!source) {
                                   return source.failure();
                               }
                               return source.value().url;
                           });
                       },
                   .scopePrefix =
                       [this]() {
                           // Empty while no account is known.
                           const QString scope = core::track_keys::downloadScopeKey(m_remote.downloadScope());
                           return scope.isEmpty() ? QString()
                                                  : QStringLiteral("download|") + scope + QLatin1Char('\n');
                       },
                   .metered = [this]() { return m_network.metered() || !m_network.online(); },
                   .onBattery = [this]() { return m_power.onBattery(); }})
    , m_player({.audio = m_audio, .settings = m_settings, .tracks = m_tracks, .resolver = m_resolver, .clock = m_clock},
               core::QueueEngine())
    , m_podcastRepository(m_database)
    , m_episodePlaces({.repository = m_podcastRepository,
                       .gate = m_userDataGate,
                       .account = [this]() { return podcastAccount(); }})
    , m_followedPodcasts({.repository = m_podcastRepository,
                          .gate = m_userDataGate,
                          .account = [this]() { return podcastAccount(); }})
    , m_persistence({.player = m_player,
                     .settings = m_settings,
                     .tracks = m_tracks,
                     .library = m_library,
                     .episodePlaces = m_episodePlaces,
                     .userDataGate = m_userDataGate,
                     .clock = m_clock},
                    m_paths)
    , m_addonPreparer(m_player, m_mode, m_addonResolver)
    , m_accountPreparer(m_player, m_accountResolver)
    , m_addonManifests({.addons = m_addonList, .client = m_addonClient, .mode = m_mode, .clock = m_clock})
    , m_addonHomeRows({.addons = m_addonList,
                       .client = m_addonClient,
                       .mode = m_mode,
                       .clock = m_clock,
                       .audience =
                           [this]() {
                               return core::addon::AddonAudience{
                                   .country = m_homeCountry.wanted(),
                                   .language = QLocale().name().section(QLatin1Char('_'), 0, 0)};
                           }})
    , m_mediaBridge({.player = m_player, .controls = m_mediaControls, .settings = m_settings, .clock = m_clock})
    , m_pictureDisk(m_paths.pictureCacheFolder())
    , m_artwork({.client = m_accountClient,
                 .session = m_session,
                 .mode = m_mode,
                 .http = m_http,
                 .clock = m_clock,
                 .disk = &m_pictureDisk})
    , m_downloadArtwork(m_downloads, m_artwork)
    , m_outbox(m_database)
    , m_sync({.transport = m_accountClient,
              .session = m_session,
              .mode = m_mode,
              .accounts = m_accounts,
              .outbox = m_outbox,
              .settings = m_settings,
              .gate = m_userDataGate,
              .clock = m_clock,
              .nowUtc = {}})
    , m_syncScheduler({.sync = m_sync, .session = m_session, .mode = m_mode, .network = m_network, .clock = m_clock})
    , m_signOut({.session = m_session,
                 .outboundSync = m_sync,
                 .storage = m_accounts,
                 .settings = m_settings,
                 .gate = m_userDataGate,
                 .idleTimeout = std::chrono::seconds(30)})
    , m_accountEditor({.client = m_accountClient,
                       .session = m_session,
                       .mode = m_mode,
                       .accounts = m_accounts,
                       .outbox = m_outbox,
                       .sync = m_sync,
                       .gate = m_userDataGate,
                       .nowUtc = {},
                       .newEventId = {}})
    , m_followedArtists(m_database)
    , m_artistFollows({.client = m_accountClient,
                       .session = m_session,
                       .mode = m_mode,
                       .followed = m_followedArtists,
                       .gate = m_userDataGate})
    , m_listsAddress(core::melometa::listsAddress())
    , m_homeCountry(m_settings, m_http, m_listsAddress)
    , m_melometa({.transport = m_http,
                  .clock = m_clock,
                  .userAgent = core::AppIdentity::publicUserAgent(),
                  .songListFile = m_paths.songListFile(),
                  .dailyListsFile = m_paths.dailyListsFile(),
                  .homeCountry = [this]() { return m_homeCountry.wanted(); },
                  .answersFolder = m_paths.pictureCacheFolder() + QStringLiteral("/melometa"),
                  .languages = core::melometa::wikipediaLanguages(QLocale::system().name())})
    , m_addonBroadcasts({.addons = m_addonList,
                         .client = m_addonClient,
                         .country = [this]() { return m_homeCountry.wanted(); }})
    , m_broadcasts({.sourceInUse = [this]() -> core::catalog::BroadcastSource& { return broadcastSource(); },
                    .radiometa = [this](const QString& name,
                                        const QString& country) { return m_radiometa.stations(name, country); },
                    .mode = m_mode})
    , m_addonSearch({.addons = m_addonList,
                     .client = m_addonClient,
                     .fallback = m_melometa.search(),
                     .fallbackOn = [this]() { return m_mode.melometaInUse(); },
                     .broadcasts = &m_broadcasts,
                     .country = [this]() { return m_homeCountry.wanted(); }})
    , m_typingAddonSearch({.addons = m_addonList,
                           .client = m_addonClient,
                           .fallback = m_melometa.typingSearch(),
                           .fallbackOn = [this]() { return m_mode.melometaInUse(); },
                           .country = [this]() { return m_homeCountry.wanted(); }})
    , m_addonPages({.addons = m_addonList,
                    .client = m_addonClient,
                    .country = [this]() { return m_homeCountry.wanted(); }})
    , m_newEpisodes({.followed = m_followedPodcasts,
                     .sourceKnows = [this]() { return m_mode.builtInServiceSelected(); },
                     .fromSource = [this]() { return m_catalog.newEpisodes(); },
                     .page =
                         [this](const core::account::LibraryArtistIdentity& podcast) {
                             return usesAddons() ? providerAlbumDetail(podcast, {})
                                                 : m_catalog.providerAlbum(podcast, {});
                         }})
    , m_podcastSync({.followed = m_followedPodcasts,
                     .places = m_episodePlaces,
                     .isInUse = [this]() { return m_mode.builtInServiceSelected(); },
                     .library = [this]() { return m_catalog.podcastLibrary(); },
                     .follow = [this](const QString& id,
                                      const QByteArray& body) { return m_catalog.followPodcast(id, body); },
                     .unfollow = [this](const QString& id) { return m_catalog.unfollowPodcast(id); },
                     .savePlace = [this](const QString& id,
                                         const QByteArray& body) { return m_catalog.saveEpisodePlace(id, body); }})
    , m_homeLists({.melometa = m_melometa.dailyLists(),
                   .melometaOn = [this]() { return m_mode.melometaInUse(); },
                   .addons = m_addonHomeRows,
                   .country = [this]() { return m_homeCountry.wanted(); }})
    , m_addonRadio({.addons = m_addonList,
                    .client = m_addonClient,
                    .country = [this]() { return m_homeCountry.wanted(); }})
    , m_personalRows({.addons = m_addonList,
                      .radio = m_addonRadio,
                      .pages = m_addonPages,
                      .today = [] { return QDate::currentDate(); },
                      .library = [this]() { return m_library.loadTracks(); }})
    , m_songSkipper({.player = m_player,
                     .mode = m_mode,
                     .addons = m_addonList,
                     .client = m_addonClient,
                     .playedAs = [this](const core::Track& track) { return m_addonResolver.playedAs(track); },
                     .askServer = [this](const QString& sourceUrl) { return m_catalog.skips(sourceUrl); },
                     .isOn = [this]() { return m_settings.boolean(core::settings::keys::SkipTalking, true); }})
    , m_loudnessFinder({.sources = m_resolver,
                        .downloader = m_streamDownloader,
                        .reader = m_loudnessReader,
                        .mayFetch =
                            [this]() {
                                return !m_network.metered()
                                    && !m_settings.boolean(core::settings::keys::DataSaver, false);
                            }})
    , m_evenVolume(m_player, m_loudnessFinder,
                   [this]() { return m_settings.boolean(core::settings::keys::EvenVolume, false); })
    , m_podcastSpeed(m_player, m_settings)
    , m_addonLyrics({.addons = m_addonList,
                     .client = m_addonClient,
                     .builtIn = [this](const core::lyrics::LyricsQuery& query) { return m_melometa.lyrics().find(query); },
                     .builtInOn = [this]() { return m_mode.melometaInUse(); }})
    , m_listsDownload({.transport = m_http,
                       .clock = m_clock,
                       .gate = m_userDataGate,
                       .userAgent = core::AppIdentity::publicUserAgent(),
                       .address = m_listsAddress,
                       .paths = {.songList = m_paths.songListFile(),
                                 .dailyLists = m_paths.dailyListsFile(),
                                 .record = m_paths.listsRecordFile()},
                       .allowed = [this]() { return m_mode.melometaInUse(); },
                       .online = [this]() { return m_network.online(); },
                       .metered = [this]() { return m_network.metered(); },
                       .homeCountry = [this]() { return m_homeCountry.wanted(); }})
    , m_foundDetails(m_database)
    , m_missingDetails({.details = m_foundDetails,
                        .covers = m_artworkCache,
                        .gate = m_userDataGate,
                        .findAlbum = [this](const core::AlbumLookup& lookup) { return m_melometa.albums().find(lookup); },
                        .fetchPicture =
                            [this](const QString& address) {
                                return m_artwork.fetch(address, {}, core::remote::ArtworkService::Priority::Backfill);
                            },
                        .allowed =
                            [this]() {
                                return m_mode.capabilities().lookUpMissingDetails
                                    && m_librarySettings.findsMissingDetails() && m_network.online()
                                    && !m_network.metered();
                            }})
    , m_catalog({.client = m_catalogClient,
                 .session = m_session,
                 .accounts = m_accounts,
                 .settings = m_settings,
                 .clock = m_clock,
                 .tags = core::catalog::SourceTags::fromConfig(m_privateConfig)})
    , m_servedWorld(m_catalog)
    , m_savedStationRows(m_database)
    , m_savedStations(m_savedStationRows, m_userDataGate)
    , m_missingFiles([this]() { return m_library.loadTracks(false, true); })
    , m_trackActions({.player = m_player,
                      .tracks = m_tracks,
                      .collections = m_collections,
                      .groups = m_groups,
                      .mode = m_mode,
                      .gate = m_userDataGate,
                      .account = &m_accountEditor,
                      .savedStations = &m_savedStations,
                      .missingFiles = &m_missingFiles})
    , m_collectionActions(m_collections, m_userDataGate)
    , m_homeMixes(m_library, m_groups, [] { return QDate::currentDate(); })
    , m_connectClient({.requestTicket =
                           [this]() {
                               return sendAccount(core::net::HttpMethod::Post,
                                                  QStringLiteral("/v1/music/connect/ticket"), QByteArrayLiteral("{}"));
                           },
                       .apiOrigin = [this]() { return m_accountClient.baseOrigin(); },
                       .makeSocket = []() -> std::unique_ptr<core::connect::IConnectSocket> {
                           return std::make_unique<core::connect::WebSocketConnectSocket>();
                       },
                       .clock = m_clock,
                       .random = []() { return QRandomGenerator::global()->generateDouble(); },
                       .deviceId = connectDeviceId(m_settings),
                       .deviceName = core::AppIdentity::displayName()})
    , m_connectSync({.client = m_connectClient,
                     .player = m_player,
                     .clock = m_clock,
                     .castDeviceName =
                         [this]() {
                             return m_cast.phase() == core::cast::CastController::Phase::Casting ? m_cast.deviceName()
                                                                                                 : QString();
                         }})
    , m_windowChromeViewModel(&m_windowChrome)
    , m_layout(&m_settings)
    , m_sidebar({.navigator = m_navigator,
                 .reader = m_reader,
                 .collections = m_collectionActions,
                 .actions = m_trackActions,
                 .settings = &m_settings})
    , m_playerBar(m_player, &m_connectSync, &m_trackActions)
    , m_playbackNotices(m_player, m_mode, m_toasts)
    , m_missingFilesView(m_missingFiles)
    , m_fullscreen(m_player, m_settings, m_layout, m_toasts)
    , m_queueRail(m_player, &m_connectSync)
    , m_ambient(m_player)
    , m_themeBinding(m_settings)
    , m_settingsViewModel(m_settings, m_player, m_mode)
    , m_appLanguage(m_settings)
    , m_settingsAbout({.library = m_databaseOpen ? &m_library : nullptr,
                       .links = m_externalLinks,
                       .dataRoot = m_paths.root()})
    , m_source({.mode = m_mode,
                .session = m_session,
                .accountClient = m_accountClient,
                .signOut = m_signOut,
                .serverChoice = m_accountServerChoice,
                .links = m_externalLinks})
    , m_addons({.mode = m_mode,
                .addons = m_addonList,
                .status = m_addonStatus,
                .fetchPicture = [this](const QString& url) { return m_artwork.fetch(url); }})
    , m_profile({.settings = m_settings,
                 .mode = m_mode,
                 .session = m_session,
                 .signOut = m_signOut,
                 .navigator = m_navigator})
    , m_librarySettings({.settings = m_settings,
                         .scanner = m_scanner,
                         .gate = m_userDataGate,
                         .picker = m_folderPicker,
                         .links = m_externalLinks})
    , m_trackMenu(m_trackActions, &m_toasts)
    , m_playHistory({.library = m_library, .player = m_player, .actions = m_trackActions, .trackMenu = m_trackMenu})
    , m_libraryPage({.library = m_library,
                     .groups = m_groups,
                     .actions = m_trackActions,
                     .collections = m_collectionActions,
                     .mixes = m_homeMixes,
                     .player = m_player,
                     .scanner = m_scanner,
                     .trackMenu = m_trackMenu,
                     .navigator = m_navigator,
                     .mode = &m_mode,
                     .share = &m_share,
                     .download =
                         [this](const QString& title, const QString& subtitle, const QString& artwork,
                                const QList<core::Track>& tracks) {
                             return m_offline.downloadTracks(title, subtitle, artwork, tracks);
                         },
                     .settings = &m_settings,
                     .follows = &m_artistFollows})
    , m_catalogArtist({.catalog = m_catalog,
                       .client = m_catalogClient,
                       .accountClient = m_accountClient,
                       .session = m_session,
                       .actions = m_trackActions,
                       .trackMenu = m_trackMenu,
                       .navigator = m_navigator,
                       .share = &m_share,
                       .providerPages =
                           [this]() {
                               return !m_mode.capabilities().browseCatalogue
                                   && m_mode.capabilities().openOnlineArtistPages;
                           },
                       .providerArtist =
                           [this](const core::account::LibraryArtistIdentity& identity) {
                               if (core::addon::AddonPages::isAddons(identity)) {
                                   return m_addonPages.artist(identity);
                               }
                               return QtFuture::makeReadyValueFuture(core::Result<core::catalog::Detail>(core::Failure::of(
                                   core::FailureKind::NotAvailable, QStringLiteral("Nothing here knows this artist."))));
                           },
                       .follows = &m_artistFollows,
                       .providerAlbum =
                           [this](const core::account::LibraryArtistIdentity& identity, const QString& artist) {
                               // As the album page loads it (m_catalogPage).
                               if (!m_mode.capabilities().browseCatalogue && m_mode.capabilities().openOnlineAlbumPages) {
                                   return providerAlbumDetail(identity, artist);
                               }
                               return m_catalog.providerAlbum(identity, artist);
                           },
                       .melometa = &m_melometa.pages()})
    , m_lyricsService(
          [this](const core::lyrics::LyricsQuery& query) {
              return usesAddons() ? m_addonLyrics.find(query)
                                  : m_remote.lyrics(query).then(&core::lyrics::readLyricsAnswer);
          },
          [this]() { return m_mode.capabilities().showLyrics ? m_remote.scopeKey() : QString(); })
    , m_pendingExtras(m_paths.downloadExtrasFolder())
    , m_downloadExtras({.downloads = m_downloads,
                        .pending = m_pendingExtras,
                        .canFetch =
                            [this](const core::DownloadItem& item) {
                                // An account cover link loads only in Account mode.
                                const bool coverReachable = core::net::accountCoverLinkPath(item.artworkUrl).isEmpty()
                                    || m_mode.accountSelected();
                                return m_mode.capabilities().downloadSongs && m_network.online()
                                    && m_lyricsService.available() && coverReachable;
                            },
                        .cover =
                            [this](const core::DownloadItem& item) {
                                return m_artwork.fetch(item.artworkUrl, item.sourceUrl,
                                                       core::remote::ArtworkService::Priority::Backfill);
                            },
                        .lyrics =
                            [this](const core::DownloadItem& item) {
                                return m_lyricsService.lyricsFor(downloadedSong(item));
                            },
                        .inUse =
                            [this](const QString& filePath) {
                                // The song shown at launch is not opened until it plays.
                                const std::optional<core::Track>& current = m_player.currentTrack();
                                return current && m_player.state() != core::PlayerController::State::Idle
                                    && m_resolver.localFile(*current) == filePath;
                            },
                        .write = {}})
    , m_downloadIndex({.downloads = m_downloads,
                       .tags = m_tagReader,
                       .tracks = m_tracks,
                       .gate = m_userDataGate})
    , m_autoplayQueue(m_player)
    , m_autoplay(m_autoplayQueue,
                 {.related =
                      [this](const core::Track& seed) {
                          return usesAddons()
                              ? m_addonRadio.like(seed)
                              : m_remote.related(seed).then(&core::catalog::parseProviderTrackListResult);
                      },
                  .search =
                      [this](const QString& query) {
                          // Mixes search only where they may play.
                          if (!m_mode.capabilities().playRadio) {
                              return QtFuture::makeReadyValueFuture(core::Result<QList<core::Track>>(
                                  core::Failure::of(core::FailureKind::NotAvailable, QStringLiteral("No mixes here."))));
                          }
                          return usesAddons()
                              ? m_addonRadio.search(query)
                              : m_remote.search(query).then(&core::catalog::parseProviderTrackListResult);
                      },
                  .history =
                      [this]() {
                          QList<core::Track> recent = m_library.loadHistoryTracks();
                          if (const std::optional<core::home::HomeLibrary> account = accountHomeLibrary()) {
                              recent += account->history;
                          }
                          return recent;
                      },
                  .knowsRelated =
                      [this](const core::Track& seed) {
                          // Addons go by a song's name when it has no link.
                          return usesAddons() ? m_mode.capabilities().playRadio : !seed.sourceUrl.isEmpty();
                      }})
    , m_linkImport({.remote = m_remote,
                    .tracks = m_tracks,
                    .collections = m_collections,
                    .gate = m_userDataGate,
                    .accountEditor = &m_accountEditor,
                    .toAccount = [this]() { return m_mode.capabilities().editServerPlaylists; },
                    .fromAddons =
                        [this](const QString& link) {
                            return core::addon::importFromAddons(&m_addonList, m_addonList, m_addonClient, link);
                        },
                    .usesAddons = [this]() { return usesAddons(); }})
    , m_savedAlbums(m_linkImport, m_collections, m_collectionActions)
    , m_lyrics(m_player, m_lyricsService,
               [this](const core::Track& track) {
                   const QString file = m_resolver.localFile(track);
                   if (file.isEmpty()) {
                       return QtFuture::makeReadyValueFuture(std::optional<core::lyrics::LyricsResult>());
                   }
                   const core::downloads::PendingExtrasStore* pending = &m_pendingExtras;
                   return QtConcurrent::run([file, pending]() -> std::optional<core::lyrics::LyricsResult> {
                       if (std::optional<core::lyrics::LyricsResult> saved = core::downloads::readSavedLyrics(file)) {
                           return saved;
                       }
                       // Fetched for a download whose file could not take them yet.
                       const std::optional<core::downloads::SongFileExtras> kept = pending->load(file);
                       if (!kept || (kept->plainLyrics.trimmed().isEmpty() && kept->syncedLyrics.isEmpty())) {
                           return std::nullopt;
                       }
                       core::lyrics::LyricsResult words;
                       words.found = true;
                       words.source = QStringLiteral("saved");
                       words.plain = kept->plainLyrics;
                       words.synced = kept->syncedLyrics;
                       return words;
                   });
               },
               [this]() { return !core::mode::keepsLibraryOnThisPc(m_mode.mode()); })
    , m_lyricsNotes({.player = m_player,
                     .lyrics = m_lyrics,
                     .settings = m_settings,
                     .pronunciation = core::lyrics::Pronunciation(platform::windows::chineseReading()),
                     .findWriters =
                         [this](const core::Track& track) {
                             // An account service does not name them, so Melometa fills in there too.
                             if (m_mode.onlyThisPc() || !m_mode.melometaEnabled()) {
                                 return QtFuture::makeReadyValueFuture(
                                     core::melometa::Songwriters::Outcome(QStringList()));
                             }
                             return m_melometa.songwriters().find(track.title, track.artist);
                         }})
    , m_offlineArtistPhotos(m_catalog, m_paths.pictureCacheFolder() + QStringLiteral("/artist-photos.json"))
    , m_offline({.downloads = m_downloads,
                 .actions = m_trackActions,
                 .reader = m_reader,
                 .trackMenu = m_trackMenu,
                 .toasts = m_toasts,
                 .picker = m_folderPicker,
                 .currentTrack =
                     [this]() {
                         return m_connectSync.isRemote() ? m_connectSync.remote().track : m_player.currentTrack();
                     },
                 .canDownload = [this]() { return m_mode.capabilities().downloadSongs; },
                 .stableKey =
                     [this](const core::Track& track) {
                         return core::track_keys::downloadStableKey(m_remote.downloadScope(), track);
                     },
                 .settings = &m_settings,
                 .artistPhotos = &m_offlineArtistPhotos})
    , m_audioOutput(m_audioOutputs, m_audio, m_settings)
    , m_share([this](const QByteArray& body) { return sendAccount(core::net::HttpMethod::Post, QStringLiteral("/v1/music/shares"), body); },
              [this]() {
                  return m_mode.capabilities().createShareLinks && m_session.captureOperation().has_value();
              },
              m_toasts)
    , m_moreByArtist({.catalog = m_catalog,
                      .navigator = m_navigator,
                      .opensArtists = [this]() { return m_mode.capabilities().openOnlineArtistPages; },
                      .usesCatalogue = [this]() { return m_mode.capabilities().browseCatalogue; },
                      .melometa = &m_melometa.pages(),
                      .addonPages = &m_addonPages})
    , m_moreLikeThis({.catalog = m_catalog,
                      .navigator = m_navigator,
                      .usesCatalogue = [this]() { return m_mode.capabilities().browseCatalogue; }})
    , m_collectionPage({.library = m_library,
                        .actions = m_trackActions,
                        .collections = m_collectionActions,
                        .mixes = m_homeMixes,
                        .player = m_player,
                        .settings = m_settings,
                        .trackMenu = m_trackMenu,
                        .navigator = m_navigator,
                        .share = &m_share,
                        .download =
                            [this](const QString& title, const QString& subtitle, const QString& artwork,
                                   const QList<core::Track>& tracks) {
                                return m_offline.downloadTracks(title, subtitle, artwork, tracks);
                            },
                        .moreByArtist = &m_moreByArtist,
                        .moreLikeThis = &m_moreLikeThis})
    , m_artistPage({.library = m_library,
                    .actions = m_trackActions,
                    .player = m_player,
                    .trackMenu = m_trackMenu,
                    .navigator = m_navigator,
                    .follows = m_artistFollows,
                    .toasts = m_toasts})
    , m_libraryArtist({.library = m_library,
                       .actions = m_trackActions,
                       .player = m_player,
                       .follows = m_artistFollows,
                       .trackMenu = m_trackMenu,
                       .toasts = m_toasts})
    , m_accountArtists({.client = m_accountClient,
                        .session = m_session,
                        .mode = m_mode,
                        .follows = m_artistFollows,
                        .navigator = m_navigator,
                        .toasts = &m_toasts,
                        .settings = &m_settings})
    , m_welcome({.client = m_accountClient,
                 .session = m_session,
                 .sync = m_sync,
                 .accounts = m_accounts,
                 .settings = m_settings,
                 .catalog = &m_catalog,
                 .regionName = [this]() { return m_regionLanguages.regionName(); }})
    , m_connectivity(m_session, m_mode)
    , m_regionLanguages({.catalog = m_catalog,
                         .client = m_catalogClient,
                         .accountClient = m_accountClient,
                         .session = m_session,
                         .settings = m_settings,
                         .clock = m_clock,
                         .toasts = m_toasts})
    , m_catalogPage({.catalog = m_catalog,
                     .editor = m_accountEditor,
                     .actions = m_trackActions,
                     .trackMenu = m_trackMenu,
                     .navigator = m_navigator,
                     .share = &m_share,
                     .download =
                         [this](const QString& title, const QString& subtitle, const QString& artwork,
                                const QList<core::Track>& tracks) {
                             return m_offline.downloadTracks(title, subtitle, artwork, tracks);
                         },
                     .providerPages =
                         [this]() {
                             return !m_mode.capabilities().browseCatalogue && m_mode.capabilities().openOnlineAlbumPages;
                         },
                     .providerAlbum =
                         [this](const core::account::LibraryArtistIdentity& identity, const QString& artist) {
                             return providerAlbumDetail(identity, artist);
                         },
                     .melometa = &m_melometa.pages(),
                     .savedAlbums = &m_savedAlbums,
                     .dailyLists = &m_homeLists,
                     .similarSongs = &m_melometa.similarSongs(),
                     .addonsInUse = [this]() { return usesAddons(); },
                     .servedWorld = &m_servedWorld,
                     .addonRows = &m_addonHomeRows,
                     .personalRows = &m_personalRows,
                     .addonPages = &m_addonPages,
                     .moreByArtist = &m_moreByArtist,
                     .moreLikeThis = &m_moreLikeThis})
    , m_albumLinks({.navigator = m_navigator,
                    .page = m_catalogPage,
                    .catalogueReady = [this]() { return m_mode.capabilities().browseCatalogue; },
                    .accountSelected = [this]() { return m_mode.accountSelected(); }})
    , m_collectionEditor(m_collectionActions, m_navigator, m_toasts)
    , m_catalogItemMenu({.catalog = m_catalog,
                         .actions = m_trackActions,
                         .navigator = m_navigator,
                         .toasts = m_toasts,
                         .share = &m_share,
                         .canDownload = [this]() { return m_mode.capabilities().downloadSongs; },
                         .download =
                             [this](const QString& title, const QString& subtitle, const QString& artwork,
                                    const QList<core::Track>& tracks) {
                                 return m_offline.downloadTracks(title, subtitle, artwork, tracks);
                             },
                         .providerAlbum =
                             [this](const core::account::LibraryArtistIdentity& identity, const QString& artist) {
                                 return providerAlbumDetail(identity, artist);
                             }})
    , m_home({.library = m_library,
              .actions = m_trackActions,
              .collections = m_collectionActions,
              .player = m_player,
              .scanner = m_scanner,
              .mixes = m_homeMixes,
              .trackMenu = m_trackMenu,
              .navigator = m_navigator,
              .catalog = &m_catalog,
              .mode = &m_mode,
              .sync = &m_sync,
              .session = &m_session,
              .dailyLists = &m_homeLists,
              .homeCountry = &m_homeCountry,
              .similarSongs = &m_melometa.similarSongs(),
              .listsToCome = [this]() { return m_listsDownload.isBringingHomeLists(); },
              .addonRows = &m_addonHomeRows,
              .personalRows = &m_personalRows,
              .share = &m_share,
              .download =
                  [this](const QString& title, const QString& subtitle, const QString& artwork,
                         const QList<core::Track>& tracks) {
                      return m_offline.downloadTracks(title, subtitle, artwork, tracks);
                  },
              .itemMenu = &m_catalogItemMenu})
    , m_worldPages({.lists = m_homeLists,
                    .actions = m_trackActions,
                    .player = m_player,
                    .trackMenu = m_trackMenu,
                    .navigator = m_navigator,
                    .fetchCountry = [this](const QString& code) { return m_listsDownload.fetchCountry(code); },
                    .servedLists = [this]() { return m_home.servedLists(); },
                    .servedWorld = &m_servedWorld})
    , m_podcasts({.broadcasts = [this]() -> core::catalog::BroadcastSource& { return broadcastSource(); },
                  .places = m_episodePlaces,
                  .followed = m_followedPodcasts,
                  .newEpisodes = m_newEpisodes,
                  .actions = m_trackActions,
                  .player = m_player,
                  .trackMenu = m_trackMenu,
                  .navigator = m_navigator,
                  .country = [this]() { return broadcastCountry(); }})
    , m_podcastTopic({.broadcasts = [this]() -> core::catalog::BroadcastSource& { return broadcastSource(); },
                      .navigator = m_navigator,
                      .country = [this]() { return broadcastCountry(); }})
    , m_podcast({.read = podcastReader(),
                 .places = m_episodePlaces,
                 .followed = m_followedPodcasts,
                 .actions = m_trackActions,
                 .player = m_player,
                 .trackMenu = m_trackMenu,
                 .navigator = m_navigator,
                 .download =
                     [this](const QString& title, const QString& subtitle, const QString& artwork,
                            const QList<core::Track>& episodes) {
                         return m_offline.downloadTracks(title, subtitle, artwork, episodes);
                     }})
    , m_podcastMenu({.read = podcastReader(),
                     .places = m_episodePlaces,
                     .followed = m_followedPodcasts,
                     .actions = m_trackActions,
                     .player = m_player,
                     .toasts = m_toasts})
    , m_podcastSpeedView(m_podcastSpeed)
    , m_stations({.broadcasts = m_broadcasts,
                  .reader = m_reader,
                  .actions = m_trackActions,
                  .player = m_player,
                  .trackMenu = m_trackMenu,
                  .navigator = m_navigator,
                  .country = [this]() { return broadcastCountry(); }})
    , m_liveRadio(m_playerBar, m_player, m_trackActions, m_trackMenu,
                  [this](const QString& words) { searchFor(words); })
    , m_recentSearches(m_settings, [this]() { return sourceName(); })
    , m_localSearch(m_library, m_groups)
    , m_typingLibrarySearch(m_library, m_groups, ui::LocalSearchSource::Playlists::All)
    , m_search({.source = m_localSearch,
                .groups = m_groups,
                .actions = m_trackActions,
                .player = m_player,
                .recent = m_recentSearches,
                .trackMenu = m_trackMenu,
                .navigator = m_navigator,
                .accountLibrary = [this]() { return accountHomeLibrary(); },
                .catalog = &m_catalog,
                .online = [this]() { return m_mode.capabilities().browseCatalogue; },
                .shareCode =
                    [this](const QString& text) {
                        return core::share::shareCodeFromLink(text, m_privateConfig.accountFrontendOrigin);
                    },
                .remoteSongs =
                    [this](const QString& query) -> QFuture<core::Result<QList<core::Track>>> {
                        // The catalogue's own search covers Account mode.
                        if (!m_mode.capabilities().searchOnline || m_mode.capabilities().browseCatalogue) {
                            return QtFuture::makeReadyValueFuture(core::Result<QList<core::Track>>(QList<core::Track>()));
                        }
                        return m_remote.search(query).then(&core::catalog::parseProviderTrackListResult);
                    },
                .addonSearch = &m_addonSearch,
                .addonsInUse = [this]() { return usesAddons(); },
                .broadcasts = &m_broadcasts,
                .stationsApart =
                    [this]() {
                        // The addons' search and a chosen server's have them.
                        const bool radiometaAdds = m_mode.radiometaInUse() && !m_mode.otherStationsOffered();
                        return !usesAddons() && (m_mode.builtInServiceSelected() || radiometaAdds);
                    },
                .hasPodcasts = [this]() { return m_mode.capabilities().playPodcasts; },
                .hasStations = [this]() { return m_mode.capabilities().playStations; },
                .worldGenres = m_home.worldGenres()})
    , m_searchSuggester({.library = m_typingLibrarySearch,
                         .catalog = &m_catalog,
                         .usesAccount = [this]() { return m_mode.capabilities().browseCatalogue; },
                         .addonSearch = &m_typingAddonSearch,
                         .usesAddons = [this]() { return usesAddons(); },
                         .serverSongs =
                             [this](const QString& query) {
                                 return m_remote.search(query).then(&core::catalog::parseProviderTrackListResult);
                             },
                         .usesServer =
                             [this]() {
                                 return m_mode.capabilities().searchOnline && !m_mode.capabilities().browseCatalogue;
                             }})
    , m_searchBox({.suggester = m_searchSuggester,
                   .recent = m_recentSearches,
                   .results = m_search,
                   .actions = m_trackActions,
                   .trackMenu = m_trackMenu,
                   .navigator = m_navigator})
    , m_cleanup({.gate = m_userDataGate,
                 .scanner = m_scanner,
                 .player = m_player,
                 .tracks = m_tracks,
                 .settings = m_settings,
                 .session = m_session,
                 .mode = m_mode,
                 .addons = m_addonList,
                 .stateFile = m_paths.stateFile(),
                 .coverFolder = m_paths.thumbsFolder(),
                 .pictureFolder = m_paths.pictureCacheFolder(),
                 .removeLists = [this]() { return m_listsDownload.removeAll(); }})
    , m_dataSettings(m_cleanup, m_toasts)
    , m_appDataReset({.signOut = m_signOut,
                      .session = m_session,
                      .player = m_player,
                      .settings = m_settings,
                      .artwork = m_artwork,
                      .removeLists =
                          [this]() {
                              const bool removed = m_listsDownload.removeAll();
                              m_listsDownload.update();
                              return removed;
                          }})
    , m_dataPrivacy({.client = m_accountClient, .session = m_session, .sync = m_sync, .reset = m_appDataReset})
    , m_placementKeeper(m_windowPlacement, m_settings)
    , m_closeToTray(m_tray,
                    m_settings,
                    {.togglePlay = [this]() { m_player.togglePlay(); },
                     .next = [this]() { m_player.next(); },
                     .previous = [this]() { m_player.previous(); }})
    , m_presence(m_privateConfig.discordClientId)
    , m_cast({.browser = m_dnsBrowser,
              .player = m_player,
              .resolverFor = [this](const core::Track& track) -> core::TrackSourceResolver& {
                  if (core::radiometa::isForRadiometa(track, m_mode)) {
                      return m_radiometa;
                  }
                  return m_accountResolver;
              },
              .castAllowed = [this]() { return m_mode.capabilities().castToDevices; },
              .makeTransport = []() -> std::unique_ptr<core::cast::ICastTransport> {
                  return std::make_unique<core::cast::SslCastTransport>();
              }})
    , m_castViewModel(m_cast, &m_connectClient, &m_connectSync)
    , m_equalizer(m_settings)
    , m_historyImport({.gate = m_userDataGate,
                       .accountId = [this]() {
                           return m_mode.capabilities().importLocalHistory
                                       && m_session.state() == core::account::AccountSessionState::Validated
                                   ? m_session.profile().id
                                   : QString();
                       },
                       .loadState = [this](const QString& owner) { return m_accounts.loadAccountSyncState(owner); },
                       .saveState =
                           [this](const core::db::AccountSyncState& state) {
                               return static_cast<bool>(m_accounts.saveAccountSyncState(state));
                           },
                       .candidates = [this]() { return m_library.loadLegacyRemoteHistoryImportCandidates(); },
                       .resolve = [this](const QString& url) { return m_remote.resolve(url); },
                       .enqueue =
                           [this](const core::db::PlaybackEventRecord& event) {
                               return static_cast<bool>(m_outbox.enqueuePlaybackEvent(event));
                           },
                       .sendHistory =
                           [this]() { (void)m_sync.requestSync(core::account::MusicSyncService::Lane::History); }})
    , m_historyImportViewModel(m_historyImport)
    , m_appRoot({
          .windowChrome = &m_windowChromeViewModel,
          .navigator = &m_navigator,
          .layout = &m_layout,
          .sidebar = &m_sidebar,
          .playerBar = &m_playerBar,
          .fullscreen = &m_fullscreen,
          .queueRail = &m_queueRail,
          .history = &m_playHistory,
          .toasts = &m_toasts,
          .settings = &m_settingsViewModel,
          .language = &m_appLanguage,
          .settingsAbout = &m_settingsAbout,
          .addons = &m_addons,
          .world = &m_worldPages,
          .podcasts = &m_podcasts,
          .podcastTopic = &m_podcastTopic,
          .podcast = &m_podcast,
          .podcastMenu = &m_podcastMenu,
          .podcastSpeed = &m_podcastSpeedView,
          .stations = &m_stations,
          .liveRadio = &m_liveRadio,
          .source = &m_source,
          .profile = &m_profile,
          .librarySettings = &m_librarySettings,
          .library = &m_libraryPage,
          .trackMenu = &m_trackMenu,
          .collection = &m_collectionPage,
          .localArtist = &m_artistPage,
          .libraryArtist = &m_libraryArtist,
          .collections = &m_collectionEditor,
          .home = &m_home,
          .search = &m_search,
          .searchBox = &m_searchBox,
          .dataSettings = &m_dataSettings,
        .dataPrivacy = &m_dataPrivacy,
          .accountArtists = &m_accountArtists,
          .welcome = &m_welcome,
          .connectivity = &m_connectivity,
          .regionLanguages = &m_regionLanguages,
          .catalogPage = &m_catalogPage,
          .catalogArtist = &m_catalogArtist,
          .lyrics = &m_lyrics,
          .lyricsNotes = &m_lyricsNotes,
          .catalogItemMenu = &m_catalogItemMenu,
          .offline = &m_offline,
          .missingFiles = &m_missingFilesView,
          .audioOutput = &m_audioOutput,
          .presenceAvailable = m_presence.available(),
          .cast = &m_castViewModel,
          .coverFlight = &m_coverFlight,
          .cascade = &m_pageCascade,
          .effects = &m_effects,
          .focusPlace = &m_focusPlace,
          .equalizer = &m_equalizer,
          .historyImport = &m_historyImportViewModel,
          .share = &m_share,
          .mode = &m_mode,
          .showGallery = QCoreApplication::arguments().contains(QStringLiteral("--gallery")),
      })
{
    // The song menu's Download, Remove download and Retry.
    m_trackMenu.setDownloadHooks(
        {.state = [this](const core::Track& track) { return m_offline.songDownloadState(track); },
         .run = [this](const core::Track& track, const QString& action) { m_offline.runSongDownload(track, action); }});
    startPodcasts();
    // Before any window exists, so the taskbar and the media session use it.
    // A failure is logged inside and the app runs on.
    [[maybe_unused]] const bool identitySet =
        platform::windows::WindowsAppIdentity::apply(core::AppIdentity::appUserModelId());
    ui::AppRoot::registerInstance(&m_appRoot);

    // In Account mode the mixes come from the account library, read as the
    // reference client's home model reads it.
    m_homeMixes.setAccountSource([this]() { return accountHomeLibrary(); });
    QObject::connect(&m_personalRows, &core::addon::PersonalRows::mixesChanged, &m_homeMixes,
                     [this]() { m_homeMixes.setPersonalMixes(m_personalRows.mixes()); });
    // A song menu's Go to album: an account song's album comes from the
    // catalogue (the library's own albums open in the library otherwise).
    QObject::connect(&m_trackActions, &core::TrackActions::albumRequested, &m_catalogPage, [this](const core::Track& track) {
        if (core::addon::isEpisode(track)) {
            m_podcast.openPodcastOf(track);
            return;
        }
        switch (m_trackActions.albumPageSource(track)) {
        case core::TrackActions::PageSource::Catalogue:
            m_catalogPage.openAlbumOf(track);
            break;
        case core::TrackActions::PageSource::Provider:
            m_catalogPage.openProviderAlbumOf(track);
            break;
        case core::TrackActions::PageSource::Library:
            break;
        }
    });
    // An album deleted in the library is not saved on its page either.
    QObject::connect(&m_collectionActions, &core::CollectionActions::albumsChanged, &m_catalogPage,
                     &ui::CatalogPageViewModel::changed);
    QObject::connect(&m_catalogPage, &ui::CatalogPageViewModel::saveFailed, &m_toasts,
                     [this](const QString& message) { (void)m_toasts.show(message, true); });
    // Queued: a change of source also starts the page history over.
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_albumLinks, &ui::AlbumLinkOpener::followWaiting,
                     Qt::QueuedConnection);
    QObject::connect(&m_albumLinks, &ui::AlbumLinkOpener::refused, &m_toasts,
                     [this](const QString& message) { (void)m_toasts.show(message, true); });
    QObject::connect(&m_trackActions, &core::TrackActions::playbackSourceNeeded, &m_source,
                     &ui::SourceModeViewModel::playbackSourceNeeded);
    QObject::connect(&m_playbackNotices, &ui::PlaybackNoticeToasts::playbackSourceNeeded, &m_source,
                     &ui::SourceModeViewModel::playbackSourceNeeded);
    // A file that is gone: found out by a click, or by the player as the queue reaches it.
    QObject::connect(&m_trackActions, &core::TrackActions::fileMissing, &m_playbackNotices,
                     &ui::PlaybackNoticeToasts::showFileMissing);
    QObject::connect(&m_player, &core::PlayerController::playbackNotice, &m_missingFiles,
                     [this](core::PlayerController::PlaybackNotice notice, const core::Track& track) {
                         if (notice == core::PlayerController::PlaybackNotice::FileMissing) {
                             (void)m_missingFiles.check(track);
                         }
                     });
    QObject::connect(&m_scanner, &core::LibraryScanner::finished, &m_missingFiles, &core::MissingFiles::recheck);
    m_player.setPlaybackSourceOffered([this]() { return m_mode.capabilities().offerPlaybackSource; });
    m_collectionEditor.setLinkImporter(&m_linkImport);
    QObject::connect(&m_linkImport, &core::LinkImportService::imported, &m_collectionActions,
                     [this](const QString& kind) {
                         if (kind == QLatin1StringView("playlist")) {
                             emit m_collectionActions.playlistsChanged();
                         } else {
                             emit m_collectionActions.albumsChanged();
                         }
                     });
    // Offline downloads: a finished one plays first; liked and recently
    // played songs are fetched when the rules say so; the rules are checked
    // again every few seconds and on every connection change.
    m_downloads.initialize();
    // The covers of what is downloaded, and its artists' photos, stay on
    // disk for offline use.
    m_downloadArtwork.start();
    // A file is left alone while it plays; the source decides what can be asked.
    QObject::connect(&m_player, &core::PlayerController::currentTrackChanged, &m_downloadExtras,
                     [this]() { m_downloadExtras.refresh(); });
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_downloadExtras,
                     [this]() { m_downloadExtras.refresh(); });
    QObject::connect(&m_downloadExtras, &core::downloads::DownloadExtrasService::kept, &m_lyrics,
                     [this](const QString& filePath) {
                         const std::optional<core::Track>& current = m_player.currentTrack();
                         if (current && m_resolver.localFile(*current) == filePath) {
                             m_lyrics.reload();
                         }
                     });
    m_downloadExtras.start();
    // Library lists the downloads while the source is this PC.
    QObject::connect(&m_downloadIndex, &core::downloads::DownloadLibraryIndex::indexed, &m_downloadIndex,
                     [this]() { refreshLibraryViewsSoon(); });
    m_downloadIndex.start();
    QObject::connect(&m_offline, &ui::OfflineViewModel::changed, &m_downloadArtwork,
                     [this]() { m_downloadArtwork.setExtraPictures(m_offline.artistPhotoUrls()); });
    m_downloadArtwork.setExtraPictures(m_offline.artistPhotoUrls());
    m_resolver.setDownloadLookup([this](const core::Track& track) {
        const core::track_keys::DownloadScope scope = m_remote.downloadScope();
        if (!core::mode::keepsLibraryOnThisPc(scope.mode) || !track.isRemote()) {
            return m_downloads.readyPath(core::track_keys::downloadStableKey(scope, track));
        }
        // What was downloaded from any source is a file on this PC and plays.
        for (const QString& key : core::track_keys::downloadKeysOfEverySource(scope.ownerId, track)) {
            if (const QString file = m_downloads.readyPath(key); !file.isEmpty()) {
                return file;
            }
        }
        return QString();
    });
    const auto autoDownload = [this](const core::Track& track, const QString& reason) {
        if (!m_mode.capabilities().downloadSongs || !track.isRemote() || !track.sourceUrl.startsWith(QLatin1StringView("http"))) {
            return;
        }
        // An episode is long and mostly heard once; a station has no end.
        if (core::addon::isEpisode(track) || core::addon::isStation(track)) {
            return;
        }
        const QString key = core::track_keys::downloadStableKey(m_remote.downloadScope(), track);
        (void)m_downloads.enqueue(track.title, reason, track.artworkUrl,
                                  {{key, track.sourceUrl, track.sourceTag, track.title, track.artist, track.album,
                                    track.artworkUrl, track.durationSeconds}});
    };
    QObject::connect(&m_trackActions, &core::TrackActions::songLiked, &m_downloads, [this, autoDownload](const core::Track& track) {
        if (m_downloads.snapshot().autoDownloadLiked) {
            autoDownload(track, QStringLiteral("Liked song"));
        }
    });
    QObject::connect(&m_player, &core::PlayerController::playRecorded, &m_downloads, [this, autoDownload](const core::Track& track) {
        if (m_downloads.snapshot().keepRecentOffline) {
            autoDownload(track, QStringLiteral("Recently played"));
        }
    });
    m_downloadRules.setInterval(3000);
    QObject::connect(&m_downloadRules, &QTimer::timeout, &m_downloads, [this]() { m_downloads.refreshScheduling(); });
    m_downloadRules.start();
    // Casting ends when the mode no longer allows it; its messages are toasts.
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_cast, [this]() { m_cast.refreshAllowed(); });
    QObject::connect(&m_cast, &core::cast::CastController::notice, &m_toasts,
                     [this](const QString& text) { m_toasts.show(text); });
    // After a clean sync, the one-time offer to import this PC's history.
    QObject::connect(&m_sync, &core::account::MusicSyncService::syncingChanged, &m_historyImport, [this]() {
        if (!m_sync.isSyncing() && m_sync.lastSafeError().isEmpty()) {
            m_historyImport.offerIfDue();
        }
    });
    QObject::connect(&m_historyImportViewModel, &ui::HistoryImportViewModel::message, &m_toasts,
                     [this](const QString& text) { m_toasts.show(text); });
    // Each page opened starts the cascade of its cards and rows.
    QObject::connect(&m_navigator, &ui::Navigator::currentChanged, &m_pageCascade, [this]() { m_pageCascade.restart(); });
    // A song sent to the queue from a press arcs into it.
    QObject::connect(&m_trackActions, &core::TrackActions::queued, &m_effects,
                     [this](const core::Track& track) { m_effects.trackQueued(track); });
    // The device link runs while the mode allows it (a confirmed account
    // session and a network); a casting change is reported to the others.
    const auto updateConnect = [this]() {
        if (m_mode.capabilities().controlOtherDevices) {
            m_connectClient.start();
        } else {
            m_connectClient.stop();
        }
    };
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_connectClient, updateConnect);
    // Another account signed in: the link is that account's from now on.
    QObject::connect(&m_session, &core::account::AccountSessionService::ownerChanged, &m_connectClient,
                     [this, updateConnect]() {
                         m_connectClient.stop();
                         updateConnect();
                     });
    QObject::connect(&m_connectSync, &core::connect::ConnectSync::notice, &m_toasts,
                     [this](const QString& text) { m_toasts.show(text, true); });
    updateConnect();
    QObject::connect(&m_home, &ui::HomeViewModel::historyRequested, &m_layout,
                     &ui::ShellLayoutViewModel::openHistory);
    // A queue row's menu also offers the song menu's items.
    m_queueRail.setTrackMenu(&m_trackMenu);
    m_playerBar.setTrackMenu(&m_trackMenu);
    // Discord presence follows its setting and the player.
    m_presence.setEnabled(m_settings.boolean(core::settings::keys::DiscordPresence, false));
    m_presenceVisibilityTimer.setSingleShot(true);
    QObject::connect(&m_presenceVisibilityTimer, &QTimer::timeout, &m_presence, [this]() { updatePresence(); });
    QObject::connect(&m_cast, &core::cast::CastController::phaseChanged, &m_presence, [this]() { updatePresence(); });
    QObject::connect(&m_settings, &core::SettingsStore::changed, &m_presence, [this](const QString& key) {
        namespace keys = core::settings::keys;
        const bool cardSetting = key == keys::DiscordShowSong || key == keys::DiscordLayout
            || key == keys::DiscordWhenPaused || key == keys::DiscordShowCastDevice || key == keys::DiscordSnoozeUntil;
        if (cardSetting) {
            updatePresence();
            return;
        }
        if (key.isEmpty() || key == keys::EvenVolume) {
            m_evenVolume.refresh();
        }
        if (key.isEmpty() || key == keys::DiscordPresence) {
            m_presence.setEnabled(m_settings.boolean(keys::DiscordPresence, false));
            updatePresence();
        }
    });
    QObject::connect(&m_player, &core::PlayerController::currentTrackChanged, &m_presence, [this]() { updatePresence(); });
    QObject::connect(&m_player, &core::PlayerController::stateChanged, &m_presence, [this]() { updatePresence(); });
    QObject::connect(&m_player, &core::PlayerController::durationChanged, &m_presence, [this]() { updatePresence(); });
    m_viewRefreshSoon.setSingleShot(true);
    m_viewRefreshSoon.setInterval(0);
    QObject::connect(&m_viewRefreshSoon, &QTimer::timeout, &m_viewRefreshSoon, [this]() { runDueViewRefresh(); });
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_homeMixes, [this]() { refreshMixesSoon(); });
    // Autoplay follows the player's queue; a mix that finds nothing says so.
    QObject::connect(&m_player, &core::PlayerController::autoplayExtensionWanted, &m_autoplay,
                     [this](bool queueEnded) { m_autoplay.extensionWanted(queueEnded); });
    // A recommendation requested before expiry must not resume an empty queue afterwards.
    QObject::connect(&m_player.sleepTimer(), &core::SleepTimer::expired, &m_autoplay,
                     &core::AutoplayService::invalidate);
    QObject::connect(&m_player, &core::PlayerController::contextReplaced, &m_autoplay,
                     [this]() { m_autoplay.contextReplaced(); });
    QObject::connect(&m_player, &core::PlayerController::autoplayChanged, &m_autoplay,
                     [this]() { m_autoplay.autoplaySwitched(); });
    QObject::connect(&m_player, &core::PlayerController::repeatModeChanged, &m_autoplay,
                     [this]() { m_autoplay.invalidate(); });
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_autoplay, [this]() {
        m_autoplay.invalidate();
        // The song that plays may have asked where it could not be answered.
        if (m_player.state() == core::PlayerController::State::Playing) {
            m_autoplay.extensionWanted(false);
        }
    });
    QObject::connect(&m_trackActions, &core::TrackActions::mixRequested, &m_autoplay,
                     [this](const core::Track& track) { m_autoplay.startMix(track); });
    QObject::connect(&m_autoplay, &core::AutoplayService::mixFoundNothing, &m_toasts,
                     [this]() { m_toasts.show(QCoreApplication::translate("Autoplay", "No similar songs found for this radio.")); });
    // Share links: a song from its menu or the player bar.
    QObject::connect(&m_trackActions, &core::TrackActions::shareRequested, &m_share, [this](const core::Track& track) {
        m_share.share({.kind = core::share::ShareKind::Song, .track = track},
                      QCoreApplication::translate("Share", "Could not share this song."));
    });
    // The hearts of the bar and of the Downloads page follow the account's
    // likes: they are known only once the session is checked, and change with
    // each sync.
    const auto refreshHeartsOf = [this](auto& view) {
        const auto refresh = [&view]() { view.refreshLiked(); };
        QObject::connect(&m_session, &core::account::AccountSessionService::stateChanged, &view, refresh);
        QObject::connect(&m_mode, &core::mode::ModeService::changed, &view, refresh);
        QObject::connect(&m_sync, &core::account::MusicSyncService::libraryChanged, &view, refresh);
    };
    refreshHeartsOf(m_playerBar);
    refreshHeartsOf(m_offline);
    QObject::connect(&m_trackActions, &core::TrackActions::shareRefused, &m_toasts,
                     [this](const QString& reason) { m_toasts.show(reason); });
    QObject::connect(&m_playerBar, &ui::PlayerBarViewModel::shareRequested, &m_trackActions,
                     &core::TrackActions::share);
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_share, [this]() { m_share.refresh(); });
    QObject::connect(&m_session, &core::account::AccountSessionService::stateChanged, &m_share,
                     [this]() { m_share.refresh(); });
    // Another account, key or mode asks in another scope.
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_lyrics, [this]() { m_lyrics.reload(); });
    QObject::connect(&m_songSkipper, &core::addon::SongSkipper::timelineChanged, &m_lyrics,
                     [this]() { m_lyrics.setTimeline(m_songSkipper.timeline()); });
    QObject::connect(&m_session, &core::account::AccountSessionService::ownerChanged, &m_lyrics,
                     [this]() { m_lyrics.reload(); });
    QObject::connect(&m_trackActions, &core::TrackActions::artistRequested, &m_catalogArtist,
                     [this](const core::Track& track) {
                         if (m_trackActions.artistPageSource(track) != core::TrackActions::PageSource::Library) {
                             m_catalogArtist.openArtistOf(track);
                         }
                     });

    // A sign-out that could not clear its data finishes now, unless the same
    // account signed in again (decided once the stored session was checked).
    if (!m_settings.string(core::settings::keys::PendingAccountCleanupOwnerId).isEmpty()) {
        const auto resolve = [this]() { (void)m_signOut.resolvePendingCleanup(); };
        if (storedSessionExists(m_secrets)) {
            QObject::connect(&m_session, &core::account::AccountSessionService::stateChanged, &m_signOut, resolve,
                             Qt::SingleShotConnection);
        } else {
            QMetaObject::invokeMethod(&m_signOut, resolve, Qt::QueuedConnection);
        }
    }

    core::removeRetiredApiKey(m_secrets, m_settings, m_paths.streamCacheFolder());
    // Reads the stored music source (writing the first-run default) and
    // sets the library's active context.
    m_mode.start();
    // Checks a stored account session with the service (or falls back to
    // the saved profile while offline); without one it stays signed out.
    // The chosen server first, so the stored session is checked with the
    // server that issued it.
    m_accountServerChoice.start();
    m_session.restore();

    // Songs whose files were removed since the last run leave the library
    // (marked inactive, never deleted). The files are checked on a worker.
    if (m_databaseOpen) {
        [[maybe_unused]] const bool pruning = m_scanner.pruneMissingTracks();
        m_savedStations.adoptLikedStations();
        m_sidebar.refreshPlaylists();
    }

    // A signed-out account's songs leave the player and the views.
    QObject::connect(&m_signOut, &core::account::AccountDataLifecycleService::accountDataRemoved, &m_signOut,
                     [this](const QString&) {
                         const auto isAccountSong = [](const core::Track& track) {
                             return track.origin == QLatin1StringView("account");
                         };
                         m_player.removeTracks(isAccountSong);
                         refreshLibraryViews();
                     });
    QObject::connect(&m_signOut, &core::account::AccountDataLifecycleService::signOutFinished, &m_toasts,
                     [this](const core::account::AccountLogoutResult& result) {
                         if (!result.safeError.isEmpty()) {
                             m_toasts.show(result.safeError, !result.signedOut);
                         }
                     });
    // Account songs and playlists are kept on the account in Account mode.
    m_collectionActions.setAccountEditor(&m_accountEditor);
    m_player.setAccountPlaybackSink(&m_accountEditor);
    QObject::connect(&m_accountEditor, &core::account::AccountLibraryEditor::failed, &m_toasts,
                     [this](const QString& message) { m_toasts.show(message, true); });

    // After "Delete all data" every view reads its (now empty) data again.
    QObject::connect(&m_cleanup, &core::UserDataCleanup::cleared, &m_cleanup, [this]() {
        // The downloads stay on this PC: their songs come back.
        m_downloadIndex.reindex();
        refreshLibraryViews();
        m_settingsAbout.refresh();
        m_navigator.openView(static_cast<int>(ui::Route::Kind::Home));
    });
    // The sidebar first reads its playlists before the stored session is
    // confirmed, when an account's playlists cannot be read yet; it reads
    // them again once the session is known, or changes hands.
    QObject::connect(&m_session, &core::account::AccountSessionService::restoreFinished, &m_sidebar,
                     [this]() { m_sidebar.refreshPlaylists(); });
    QObject::connect(&m_session, &core::account::AccountSessionService::ownerChanged, &m_sidebar,
                     [this]() { m_sidebar.refreshPlaylists(); });
    // Download keys name the account: the Offline page's marks and groups,
    // made while no account was known yet, are made again.
    QObject::connect(&m_session, &core::account::AccountSessionService::ownerChanged, &m_offline,
                     [this]() { m_offline.refresh(); });
    // A synced account library, or a change of music source, changes what
    // the library holds.
    QObject::connect(&m_sync, &core::account::MusicSyncService::libraryChanged, &m_sync,
                     [this]() { refreshLibraryViewsSoon(); });
    const auto followPlaybackAddons = [this]() {
        const core::addon::AddonAbilities before = m_mode.addonAbilities();
        m_mode.setAddonAbilities(m_addonList.abilities());
        const core::addon::AddonAbilities lost = before & ~m_mode.addonAbilities();
        if (lost.testAnyFlags(core::addon::PlaysAnySong) && m_mode.mode() == core::mode::SourceMode::Addons) {
            removeUnplayableSongs();
        }
    };
    followPlaybackAddons();
    QObject::connect(&m_addonList, &core::addon::AddonList::changed, &m_addonList, followPlaybackAddons);
    // Before the pages ask again, which this would cancel.
    QObject::connect(&m_homeCountry, &core::melometa::HomeCountry::changed, &m_catalog,
                     &core::catalog::CatalogService::followScope);
    // A server may be updated and take a country from now on.
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_catalog,
                     &core::catalog::CatalogService::followScope);
    QObject::connect(&m_homeCountry, &core::melometa::HomeCountry::changed, &m_podcasts,
                     &ui::PodcastsViewModel::refresh);
    QObject::connect(&m_homeCountry, &core::melometa::HomeCountry::changed, &m_podcastTopic,
                     &ui::PodcastTopicViewModel::refresh);
    QObject::connect(&m_homeCountry, &core::melometa::HomeCountry::changed, &m_stations,
                     &ui::StationsViewModel::refresh);
    QObject::connect(&m_homeCountry, &core::melometa::HomeCountry::changed, &m_addonHomeRows,
                     &core::addon::AddonHomeRows::followAudience);
    m_addonManifests.refresh();
    QObject::connect(&m_addons, &ui::AddonsViewModel::removeFailed, &m_toasts,
                     [this](const QString& message) { (void)m_toasts.show(message, true); });
    if (m_mode.melometaInUse()) {
        m_melometa.songList().warmUp();
    }
    // Before the old source's pages are left: Library stays the only page once
    // the history starts over.
    followShownViews();
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_sidebar, [this]() { followShownViews(); });
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_searchBox, &ui::SearchBoxViewModel::placeChanged);
    QObject::connect(&m_libraryPage, &ui::LibraryViewModel::contentChanged, &m_libraryArtist,
                     &ui::LibraryArtistViewModel::reload);
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_mode,
                     [this, shown = m_mode.mode(), discovering = m_mode.melometaInUse()]() mutable {
                         const bool discovers = m_mode.melometaInUse();
                         if (m_mode.mode() != shown || discovers != discovering) {
                             shown = m_mode.mode();
                             discovering = discovers;
                             // Likes made in the other mode reach the
                             // downloads' rows.
                             m_downloadIndex.reindex();
                             if (discovers) {
                                 m_melometa.songList().warmUp();
                             } else {
                                 m_melometa.songList().release();
                             }
                             leaveOldSource();
                             refreshLibraryViewsSoon();
                         }
                     });
    m_stationSources = stationSources();
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_stations, [this]() { followStationSources(); });
    QObject::connect(&m_addonList, &core::addon::AddonList::changed, &m_stations,
                     [this]() { followStationSources(); });
    startListsDownload();
    // Covers for the user's own files: after a scan, and as soon as Melometa
    // may look them up on this connection.
    const auto findMissingDetails = [this]() { m_missingDetails.update(); };
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_missingDetails, findMissingDetails);
    QObject::connect(&m_network, &platform::windows::WindowsNetworkStatus::changed, &m_missingDetails,
                     findMissingDetails);
    QObject::connect(&m_scanner, &core::LibraryScanner::finished, &m_missingDetails, findMissingDetails);
    QObject::connect(&m_librarySettings, &ui::LibrarySettingsViewModel::findsMissingDetailsChanged, &m_missingDetails,
                     findMissingDetails);
    QObject::connect(&m_missingDetails, &core::MissingDetailsFinder::changed, &m_missingDetails, [this]() {
        refreshLibraryViewsSoon();
        m_player.updateTrackDetails([this](core::Track& track) { m_foundDetails.fillIn(track); });
    });
    findMissingDetails();
    // The window's frame is kept for the next run.
    QObject::connect(qApp, &QCoreApplication::aboutToQuit, &m_placementKeeper,
                     &WindowPlacementKeeper::save);

    QObject::connect(&m_appLanguage, &ui::AppLanguageViewModel::restartRequested, qApp,
                     []() { QCoreApplication::exit(RestartExitCode); });

    // The last song comes back into the player bar once the state file is
    // read (on the file's worker); the first Play opens it.
    m_persistence.restoreAtLaunch();
}

bool CompositionRoot::usesAddons() const
{
    return m_mode.mode() == core::mode::SourceMode::Addons;
}

ui::PodcastEpisodes::Reader CompositionRoot::podcastReader()
{
    return [this](const core::account::LibraryArtistIdentity& podcast, const ui::PodcastEpisodes::Part& part) {
        return usesAddons() ? providerAlbumDetail(podcast, {})
                            : m_catalog.podcastEpisodes(podcast, part.offset, part.limit);
    };
}

QString CompositionRoot::podcastAccount() const
{
    return m_mode.accountSelected() ? m_accounts.activeAccountId() : QStringLiteral("");
}

void CompositionRoot::startPodcasts()
{
    m_trackMenu.setEpisodeHooks(
        {.isPlayed =
             [this](const core::Track& episode) -> std::optional<bool> {
                 const std::optional<core::Track>& current = m_player.currentTrack();
                 // Its place is noted again and again, which would undo the mark.
                 if (current && current->sourceUrl == episode.sourceUrl && m_player.playingOrStarting()) {
                     return std::nullopt;
                 }
                 const std::optional<core::podcasts::EpisodePlace> place = m_episodePlaces.placeOf(episode);
                 return place && place->isFinished;
             },
         .mark = [this](const core::Track& episode, bool isPlayed) { m_episodePlaces.mark(episode, isPlayed); }});
    QObject::connect(&m_podcastSync, &core::podcasts::PodcastAccountSync::followFailed, &m_toasts, [this]() {
        (void)m_toasts.show(QCoreApplication::translate("Podcasts", "Your shows could not be changed."), true);
    });
    // What was followed or heard on other devices: when the account comes into
    // use, and each time the page opens.
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_podcastSync,
                     [this, account = std::optional<QString>()]() mutable {
                         const std::optional<QString> inUse =
                             m_mode.builtInServiceSelected() ? std::optional(podcastAccount()) : std::nullopt;
                         if (std::exchange(account, inUse) != inUse) {
                             m_podcastSync.refresh();
                             m_podcasts.refresh();
                             m_podcastTopic.refresh();
                         }
                     });
    QObject::connect(&m_navigator, &ui::Navigator::currentChanged, &m_podcastSync, [this]() {
        if (m_navigator.current().kind() == ui::Route::Kind::Podcasts) {
            m_podcastSync.refresh();
        }
    });
}

QString CompositionRoot::broadcastCountry() const
{
    return m_mode.builtInServiceSelected() ? m_catalog.region() : m_homeCountry.wanted();
}

core::catalog::BroadcastSource& CompositionRoot::broadcastSource()
{
    if (usesAddons()) {
        return m_addonBroadcasts;
    }
    return m_catalog;
}

void CompositionRoot::followShownViews()
{
    const core::mode::Capabilities capabilities = m_mode.capabilities();
    const ui::SidebarViewModel::ShownViews shown{
        .offline = !core::mode::keepsLibraryOnThisPc(m_mode.mode()) || capabilities.downloadSongs,
        .podcasts = capabilities.playPodcasts,
        .stations = capabilities.playStations,
    };
    m_sidebar.setShownViews(shown);

    // A page that is gone from the sidebar closes.
    const int open = m_navigator.currentKind();
    if (!shown.offline && open == static_cast<int>(ui::Route::Kind::Offline)) {
        m_sidebar.openLibraryPage(QStringLiteral("recent"));
    }
    const bool isPodcasts = !shown.podcasts && ui::PodcastsViewModel::isPodcastPage(m_navigator.current().kind());
    const bool isStations = !shown.stations && open == static_cast<int>(ui::Route::Kind::Stations);
    if (isPodcasts || isStations) {
        m_navigator.openView(static_cast<int>(ui::Route::Kind::Home));
    }
}

QStringList CompositionRoot::stationSources() const
{
    QStringList ids{QString(core::mode::sourceModeName(m_mode.mode()))};
    // A server's stations may come and go with what is linked to it.
    if (m_mode.accountSelected() && m_mode.otherStationsOffered()) {
        ids.append(QStringLiteral("server"));
    }
    for (const core::addon::AddonConnection& addon : m_addonList.connections(core::addon::AddonAbility::Stations)) {
        ids.append(addon.addonId);
    }
    return m_mode.radiometaInUse() ? ids << core::radiometa::RadiometaId : ids;
}

void CompositionRoot::followStationSources()
{
    const QStringList sources = stationSources();
    if (sources == m_stationSources) {
        return;
    }
    const bool lostRadiometa =
        m_stationSources.contains(core::radiometa::RadiometaId) && !sources.contains(core::radiometa::RadiometaId);
    m_stationSources = sources;
    m_stations.followSource();

    // Another music source takes away more than the stations (leaveOldSource).
    const auto isLost = [this](const core::Track& track) { return core::radiometa::isForRadiometa(track, m_mode); };
    if (lostRadiometa && m_mode.radiometaOffered() && m_player.removeTracks(isLost).stoppedCurrent) {
        m_toasts.show(QCoreApplication::translate("SourceSwitch", "The radio stopped because Radiometa is off."));
    }
}

void CompositionRoot::startListsDownload()
{
    const auto update = [this]() { m_listsDownload.update(); };
    QObject::connect(&m_mode, &core::mode::ModeService::changed, &m_listsDownload, update);
    QObject::connect(&m_network, &platform::windows::WindowsNetworkStatus::changed, &m_listsDownload, update);
    QObject::connect(&m_homeCountry, &core::melometa::HomeCountry::changed, &m_listsDownload, update);

    QObject::connect(&m_listsDownload, &core::melometa::ListsDownload::bringingHomeListsChanged, &m_home,
                     &ui::HomeViewModel::followListsDownload);
    QObject::connect(&m_listsDownload, &core::melometa::ListsDownload::homeListsChanged, &m_home,
                     &ui::HomeViewModel::refresh);
    QObject::connect(&m_listsDownload, &core::melometa::ListsDownload::homeListsChanged, &m_worldPages,
                     &ui::WorldPagesViewModel::refresh);
    QObject::connect(&m_listsDownload, &core::melometa::ListsDownload::countryListsChanged, &m_worldPages,
                     &ui::WorldPagesViewModel::refresh);
    QObject::connect(&m_listsDownload, &core::melometa::ListsDownload::songListChanged, &m_home, [this]() {
        m_melometa.songList().warmUp();
        m_melometa.similarSongs().lookAgain();
        m_home.refresh();
    });
    m_listsDownload.update();
}

void CompositionRoot::showWelcomeForReview()
{
    m_welcome.open(false);
}

QFuture<core::Result<core::catalog::Detail>>
CompositionRoot::providerAlbumDetail(const core::account::LibraryArtistIdentity& identity, const QString& artist)
{
    if (core::melometa::isMelometa(identity)) {
        return m_melometa.pages().album(identity);
    }
    if (core::addon::AddonPages::isAddons(identity)) {
        return m_addonPages.list(identity, artist);
    }
    return m_remote.albumDetail(identity, artist)
        .then([identity](const core::Result<QByteArray>& answer) -> core::Result<core::catalog::Detail> {
            if (!answer) {
                return answer.failure();
            }
            return core::catalog::parseProviderAlbumDetail(answer.value(), identity);
        });
}

void CompositionRoot::showViewForReview(const QString& view)
{
    if (view == QLatin1StringView("signin")) {
        m_navigator.openSettings(QStringLiteral("accounts"));
        QTimer::singleShot(1500, &m_source, [this]() { m_source.requestSignIn(); });
        return;
    }
    // One topic of Settings: "settings-playback", "settings-addons" and so on.
    if (constexpr QLatin1StringView prefix("settings-"); view.startsWith(prefix)) {
        m_navigator.openSettings(view.sliced(prefix.size()));
        return;
    }
    if (view == QLatin1StringView("connect")) {
        m_layout.toggleConnect();
        return;
    }
    // One page of Library: "library-albums", "library-artists" and so on.
    if (constexpr QLatin1StringView prefix("library-"); view.startsWith(prefix)) {
        m_navigator.openView(static_cast<int>(ui::Route::Kind::Library));
        m_libraryPage.setTab(view.sliced(prefix.size()));
        return;
    }
    if (view == QLatin1StringView("queue")) {
        m_layout.openPanel(ui::ShellLayoutViewModel::Panel::Queue);
        return;
    }
    if (view == QLatin1StringView("history")) {
        m_layout.openHistory();
        return;
    }
    if (view == QLatin1StringView("lyrics")) {
        m_layout.openPanel(ui::ShellLayoutViewModel::Panel::Lyrics);
        return;
    }
    // The lyrics, or the queue, of a song from this PC's library.
    if (view == QLatin1StringView("song-lyrics") || view == QLatin1StringView("song-queue")) {
        playSongForReview(view == QLatin1StringView("song-lyrics") ? ui::ShellLayoutViewModel::Panel::Lyrics
                                                                   : ui::ShellLayoutViewModel::Panel::Queue);
        return;
    }
    if (view == QLatin1StringView("player")) {
        m_fullscreen.openPlayer();
        return;
    }
    if (view == QLatin1StringView("station") || view == QLatin1StringView("station-player")) {
        playStationForReview(false, view == QLatin1StringView("station-player"));
        return;
    }
    if (view == QLatin1StringView("saved-stations") || view == QLatin1StringView("saved-stations-player")) {
        playStationForReview(true, view == QLatin1StringView("saved-stations-player"));
        return;
    }
    if (view == QLatin1StringView("podcast")) {
        // The first of the popular ones, once they have loaded.
        m_navigator.push(ui::Route(ui::Route::Kind::Podcasts));
        QTimer::singleShot(4000, &m_source, [this]() { m_podcasts.openPodcast(m_podcasts.found(), 0); });
        return;
    }
    if (view == QLatin1StringView("new-episodes")) {
        m_podcasts.openLatest();
        return;
    }
    if (view == QLatin1StringView("your-shows")) {
        m_podcasts.openFollowed();
        return;
    }
    if (view == QLatin1StringView("podcast-topics") || view == QLatin1StringView("podcast-topic")) {
        // Once the popular podcasts have loaded, and the topics with them.
        m_navigator.push(ui::Route(ui::Route::Kind::Podcasts));
        QTimer::singleShot(4000, &m_source, [this, isAll = view == QLatin1StringView("podcast-topics")]() {
            if (isAll) {
                m_podcasts.openTopics();
            } else {
                m_podcasts.openTopic(0);
            }
        });
        return;
    }
    if (view == QLatin1StringView("new-playlist")) {
        m_collectionEditor.requestCreatePlaylist();
        return;
    }
    if (view == QLatin1StringView("artist")) {
        m_navigator.push(ui::Route(ui::Route::Kind::CatalogDetail, {{QStringLiteral("type"), QStringLiteral("artist")},
                                                                   {QStringLiteral("id"), QStringLiteral("1")},
                                                                   {QStringLiteral("title"), QStringLiteral("Artist")}}));
        return;
    }
    if (view == QLatin1StringView("shelf")) {
        m_navigator.push(ui::Route(ui::Route::Kind::Shelf, {{QStringLiteral("key"), QStringLiteral("newAlbums")}}));
        return;
    }
    if (view == QLatin1StringView("liked")) {
        m_navigator.push(ui::Route(ui::Route::Kind::Collection, {{QStringLiteral("kind"), QStringLiteral("system")},
                                                                 {QStringLiteral("key"), QStringLiteral("smart-liked")},
                                                                 {QStringLiteral("title"), QStringLiteral("Liked Songs")}}));
        return;
    }
    if (view == QLatin1StringView("album")) {
        // The first of the New Albums, once the shelf has loaded.
        m_navigator.push(ui::Route(ui::Route::Kind::Shelf, {{QStringLiteral("key"), QStringLiteral("newAlbums")}}));
        QTimer::singleShot(3000, &m_source, [this]() { m_catalogPage.openCard(0); });
        return;
    }
    if (view == QLatin1StringView("charts")) {
        // Of the two Homes with charts, the one that is shown.
        const ui::ChartCardModel* worlds = m_home.chartRow(ui::WorldHome::TopCharts);
        m_home.seeAll(worlds != nullptr && worlds->count() > 0 ? QString(ui::WorldHome::TopCharts)
                                                               : QStringLiteral("genreCharts"));
        return;
    }
    if (view == QLatin1StringView("playback-source")) {
        emit m_source.playbackSourceNeeded();
        return;
    }
    // With --search: the first album found, saved once it has loaded.
    if (view == QLatin1StringView("found-album-saved")) {
        m_search.openCard(QStringLiteral("albums"), 0);
        QTimer::singleShot(4000, &m_source, [this]() { m_catalogPage.toggleSave(); });
        return;
    }
    // Melometa's first genre in full.
    if (view == QLatin1StringView("genre")) {
        m_home.openGenre(0);
        return;
    }
    if (view == QLatin1StringView("mood")) {
        m_home.openMood(0);
        return;
    }
    if (view == QLatin1StringView("decade")) {
        m_home.openDecade(0);
        return;
    }
    if (view == QLatin1StringView("genres")) {
        m_navigator.push(ui::Route(ui::Route::Kind::Genres));
        return;
    }
    if (view == QLatin1StringView("decades")) {
        m_navigator.push(ui::Route(ui::Route::Kind::Decades));
        return;
    }
    if (view == QLatin1StringView("world")) {
        m_navigator.push(ui::Route(ui::Route::Kind::AroundTheWorld));
        return;
    }
    if (view == QLatin1StringView("country")) {
        m_navigator.push(ui::catalog_routes::routeForCountry(QStringLiteral("jp")));
        return;
    }
    // With --search: the top result, or the first album found.
    if (view == QLatin1StringView("found-top")) {
        m_search.openTop();
        return;
    }
    if (view == QLatin1StringView("found-album")) {
        m_search.openCard(QStringLiteral("albums"), 0);
        return;
    }
    if (view == QLatin1StringView("found-artist")) {
        m_search.openCard(QStringLiteral("artists"), 0);
        return;
    }
    // One of this PC's albums or artists: "own-album-Name", "own-artist-Name".
    for (const QString& kind : {QStringLiteral("album"), QStringLiteral("artist")}) {
        const QString prefix = QStringLiteral("own-%1-").arg(kind);
        if (view.startsWith(prefix)) {
            const QString name = view.sliced(prefix.size());
            m_libraryPage.openCollection(kind, name, name);
            return;
        }
    }
    const std::optional<ui::Route::Kind> kind = view == QLatin1StringView("library") ? std::optional(ui::Route::Kind::Library)
        : view == QLatin1StringView("settings")                                     ? std::optional(ui::Route::Kind::Settings)
        : view == QLatin1StringView("offline")                                      ? std::optional(ui::Route::Kind::Offline)
        : view == QLatin1StringView("podcasts")                                     ? std::optional(ui::Route::Kind::Podcasts)
        : view == QLatin1StringView("stations")                                     ? std::optional(ui::Route::Kind::Stations)
        : view == QLatin1StringView("browse")                                       ? std::optional(ui::Route::Kind::Browse)
                                                                                    : std::nullopt;
    if (kind) {
        m_navigator.openView(static_cast<int>(*kind));
    }
}

void CompositionRoot::openLink(const QString& link)
{
    m_albumLinks.open(link);
}

void CompositionRoot::searchFor(const QString& words)
{
    m_fullscreen.close();
    m_navigator.openView(static_cast<int>(ui::Route::Kind::Browse));
    m_search.search(words);
}

void CompositionRoot::showSearchForReview(const QString& query)
{
    searchFor(query);
}

void CompositionRoot::playSongForReview(ui::ShellLayoutViewModel::Panel panel)
{
    const QList<core::Track> songs = m_library.loadTracks();
    if (songs.isEmpty()) {
        return;
    }
    // Beside the player in use: seen, not heard.
    m_player.setMuted(true);
    m_player.playInContext(songs.constFirst(), songs);
    m_layout.openPanel(panel);
}

void CompositionRoot::playStationForReview(bool isSaved, bool isFullscreen)
{
    m_navigator.openView(static_cast<int>(ui::Route::Kind::Stations));
    QTimer::singleShot(3000, &m_source, [this, isSaved, isFullscreen]() {
        if (isSaved) {
            for (const int row : {3, 4, 6, 7}) {
                m_stations.toggleSaved(row);
            }
            m_stations.tune(0);
        }
        // Beside the player in use: seen, not heard.
        m_player.setMuted(true);
        m_layout.openPanel(ui::ShellLayoutViewModel::Panel::Queue);
        m_stations.play(m_stations.found(), 0);
        if (isFullscreen) {
            m_fullscreen.openPlayer();
        }
    });
}

QFuture<core::Result<QByteArray>> CompositionRoot::sendAccount(core::net::HttpMethod method, const QString& pathAndQuery,
                                                               const QByteArray& jsonBody)
{
    const std::optional<core::account::AccountOperationContext> context = m_session.captureOperation();
    if (!context) {
        return QtFuture::makeReadyValueFuture(
            core::Result<QByteArray>(core::Failure::of(core::FailureKind::Unauthorized, QStringLiteral("Not signed in."))));
    }
    core::account::AccountCall call;
    call.method = method;
    call.pathAndQuery = pathAndQuery;
    call.bearerSession = context->bearerSession;
    call.jsonBody = jsonBody;
    return m_accountClient.send(call).then(
        [this, context = *context](const core::Result<core::net::HttpResponse>& response) -> core::Result<QByteArray> {
            if (!response) {
                if (response.failure().kind == core::FailureKind::Unauthorized) {
                    m_session.handleUnauthorized(context);
                }
                return response.failure();
            }
            return response.value().body;
        });
}

void CompositionRoot::updatePresence()
{
    m_presenceVisibilityTimer.stop();
    const std::optional<core::Track>& track = m_player.currentTrack();
    if (!track || m_player.state() == core::PlayerController::State::Idle) {
        m_presencePausedSince = 0;
        m_presence.clear();
        return;
    }
    const bool playing = m_player.state() == core::PlayerController::State::Playing;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (playing) {
        m_presencePausedSince = 0;
    } else if (m_presencePausedSince == 0) {
        m_presencePausedSince = now;
    }
    // A pause that runs out its delay, or a sharing pause that ends, is
    // looked at again then.
    const core::presence::PresenceVisibility visibility = core::presence::presenceVisibilityFrom(m_settings);
    if (const std::optional<qint64> next =
            core::presence::nextVisibilityChange(visibility, m_presencePausedSince, now)) {
        m_presenceVisibilityTimer.start(std::chrono::seconds(*next - now));
    }
    if (!core::presence::shouldPublish(visibility, m_presencePausedSince, now)) {
        m_presence.clear();
        return;
    }

    const core::presence::PresenceOptions options = core::presence::presenceOptionsFrom(m_settings);
    const QString castDevice =
        m_cast.phase() == core::cast::CastController::Phase::Casting ? m_cast.deviceName() : QString();
    const core::presence::PresenceLines lines =
        core::presence::presenceLines(core::displayTitle(track->title), track->artist, track->album, options, castDevice);
    core::presence::PresencePayload payload;
    payload.details = lines.details;
    payload.state = lines.state;
    payload.durationSeconds = m_player.durationSeconds() > 0 ? m_player.durationSeconds() : track->durationSeconds;
    payload.positionSeconds = m_player.positionSeconds();
    payload.isPlaying = playing;
    payload.isLocal = !track->isRemote();
    if (lines.showArtwork) {
        // A public https picture or an account cover link on the account
        // service. An addon's cover may be a private link, and a music
        // service's only opens with its sign-in, so neither is passed on.
        const bool isPrivate = core::addon::isAddonSong(*track)
            || (m_accountClient.server() && m_accountClient.server()->isService());
        payload.artworkUrl = isPrivate
            ? QString()
            : core::presence::presenceArtworkUrl(track->artworkUrl, m_accountClient.baseOrigin());
    }
    m_presence.show(payload);
}

std::optional<core::home::HomeLibrary> CompositionRoot::accountHomeLibrary()
{
    if (!m_mode.accountSelected()) {
        return std::nullopt;
    }
    const QString owner = m_session.profile().id;
    const qint64 changes = m_accounts.changeCount();
    if (owner != m_homeLibraryOwner || changes != m_homeLibraryChanges) {
        const std::optional<core::db::AccountLibrarySnapshot> snapshot =
            owner.isEmpty() ? std::nullopt : m_accounts.loadAccountLibrary(owner);
        m_homeLibrary = snapshot ? std::optional(core::home::homeLibraryFromSnapshot(*snapshot)) : std::nullopt;
        m_homeLibraryOwner = owner;
        m_homeLibraryChanges = changes;
    }
    return m_homeLibrary;
}

void CompositionRoot::refreshLibraryViews()
{
    m_homeMixes.refresh(true);
    m_sidebar.refreshPlaylists();
    m_libraryPage.followLibrary();
    m_playHistory.refresh();
    m_home.refresh();
}

void CompositionRoot::leaveOldSource()
{
    // Pages behind the current one, and search results, showed the old source.
    m_navigator.startOver();
    m_search.reloadForSource();
    m_searchBox.reloadForSource();
    removeUnplayableSongs();
}

QString CompositionRoot::sourceName() const
{
    const QString mode = core::mode::sourceModeName(m_mode.mode());
    const std::optional<core::account::AccountServer>& server = m_accountClient.server();
    return m_mode.accountSelected() && server ? mode + QLatin1Char(':') + server->origin : mode;
}

void CompositionRoot::removeUnplayableSongs()
{
    // Songs only the old source could play would fail when reached. Remote
    // sources play each other's songs from their links, so only a switch to
    // this PC's files leaves any behind.
    const core::PlayerController::Removal removal =
        m_player.removeTracks([this](const core::Track& track) { return !m_resolver.canPlay(track); });
    if (m_mode.mode() == core::mode::SourceMode::Addons && (removal.stoppedCurrent || removal.removedFromQueue > 0)) {
        m_toasts.show(QCoreApplication::translate("SourceSwitch", "Online songs left the queue. Melometa doesn't play them."));
    } else if (removal.stoppedCurrent) {
        m_toasts.show(QCoreApplication::translate("SourceSwitch", "Playback stopped. Only the music on this PC plays now."));
    } else if (removal.removedFromQueue > 0) {
        m_toasts.show(QCoreApplication::translate(
            "SourceSwitch", "Removed %n online song(s) from the queue. Only the music on this PC plays now.", nullptr,
            static_cast<int>(removal.removedFromQueue)));
    }
}

void CompositionRoot::refreshLibraryViewsSoon()
{
    m_libraryViewsDue = true;
    m_viewRefreshSoon.start();
}

void CompositionRoot::refreshMixesSoon()
{
    m_mixesDue = true;
    m_viewRefreshSoon.start();
}

void CompositionRoot::runDueViewRefresh()
{
    const bool libraryViews = std::exchange(m_libraryViewsDue, false);
    const bool mixes = std::exchange(m_mixesDue, false);
    if (libraryViews) {
        refreshLibraryViews(); // the mixes too
    } else if (mixes) {
        m_homeMixes.refresh(true);
    }
}

CompositionRoot::~CompositionRoot()
{
    ui::AppRoot::registerInstance(nullptr);
    // QML is gone by now (the engine is destroyed first). Stop the sampling
    // worker, then save where playback stood and wait for the file, then
    // the pending volume, while every service still exists. The device link
    // goes first, so nothing is reported while the rest stops.
    m_connectClient.stop();
    if (m_stallWatcher) {
        m_stallWatcher->stop();
    }
    // No library read runs once the views it answers are going.
    m_reader.shutdown();
    m_cast.shutdown();
    m_ambient.shutdown();
    m_persistence.shutdown();
    m_player.shutdown();
    m_downloads.shutdown();
}

void CompositionRoot::prepareWindowSurface()
{
    const bool seeThrough = windowBackdropFor(m_settings.string(core::settings::keys::WindowBackdrop))
                            != platform::WindowBackdrop::None;
    if (seeThrough) {
        // Qt then hands Direct3D's frames to Windows with their transparency.
        QQuickWindow::setDefaultAlphaBuffer(true);
    }
    m_windowChromeViewModel.setBackdropSupported(seeThrough);
}

void CompositionRoot::createNativeWindow(QWindow& window) const
{
    if (!m_windowChromeViewModel.backdropSupported()) {
        window.create();
        return;
    }
    // Windows keeps an opaque white sheet behind a window's own drawing, which
    // would cover the backdrop. Qt leaves it out when this is set; only for
    // this moment, as programs opened from here inherit the variable.
    constexpr auto withoutSheet = "QT_QPA_DISABLE_REDIRECTION_SURFACE";
    qputenv(withoutSheet, "1");
    window.create();
    qunsetenv(withoutSheet);
}

bool CompositionRoot::showMainWindow(QQmlApplicationEngine& engine)
{
    const QList<QObject*> roots = engine.rootObjects();
    QWindow* window = roots.isEmpty() ? nullptr : qobject_cast<QWindow*>(roots.first());
    if (window == nullptr) {
        return false;
    }
    // The native window exists before it is shown, so the custom frame is in
    // place before the first frame is drawn.
    createNativeWindow(*window);
    const bool custom = m_windowChrome.attach(static_cast<quintptr>(window->winId()));
    if (!custom) {
        qCWarning(lcComposition) << "Keeping the system window frame";
    }
    m_windowChromeViewModel.setAttached(custom);
    // The folder picker is modal to the main window.
    m_librarySettings.setOwnerWindow(static_cast<quintptr>(window->winId()));
    m_offline.setOwnerWindow(static_cast<quintptr>(window->winId()));
    m_closeToTray.attach(window);
    // A second launch (the Start menu while this copy sits in the tray)
    // brings the window back the way the tray icon does.
    QCoreApplication::instance()->installNativeEventFilter(&m_activationRequests);
    QObject::connect(&m_activationRequests, &platform::windows::WindowsActivationRequests::activationRequested,
                     &m_closeToTray, &CloseToTrayController::restore);
    QObject::connect(&m_activationRequests, &platform::windows::WindowsActivationRequests::quitRequested,
                     &m_closeToTray, &CloseToTrayController::quit);
    QObject::connect(&m_activationRequests, &platform::windows::WindowsActivationRequests::linkReceived,
                     &m_albumLinks, &ui::AlbumLinkOpener::open);
    // Looping animations stop while the window is minimised or in the tray.
    QObject::connect(window, &QWindow::visibilityChanged, window, [this](QWindow::Visibility visibility) {
        if (m_motion) {
            m_motion->setWindowShown(visibility != QWindow::Minimized && visibility != QWindow::Hidden);
        }
    });
    // The endless motions hold while the window is dragged to another place
    // and while another window is in front.
    QObject::connect(&m_windowChromeViewModel, &ui::WindowChromeViewModel::changed, &m_windowChromeViewModel,
                     [this]() {
                         if (m_motion) {
                             m_motion->setWindowMoving(m_windowChromeViewModel.moving());
                         }
                     });
    if (m_motion) {
        m_motion->setWindowActive(window->isActive());
    }
    QObject::connect(window, &QWindow::activeChanged, window, [this, window]() {
        if (m_motion) {
            m_motion->setWindowActive(window->isActive());
        }
    });
    // Presses, for where the queue arc starts.
    window->installEventFilter(&m_effects);
    // The system routes the media keys to the session of this window.
    if (!m_mediaControls.attach(static_cast<quintptr>(window->winId()))) {
        qCWarning(lcComposition) << "The system media controls are not available";
    }
    if (m_theme) {
        // The frame follows the theme: a dark frame in dark mode.
        m_windowChromeViewModel.applyTheme(m_theme->dark());
        QObject::connect(m_theme, &ui::ThemeColors::changed, &m_windowChromeViewModel,
                         [this]() {
                             if (m_theme) {
                                 m_windowChromeViewModel.applyTheme(m_theme->dark());
                             }
                         });
    }
    // The material behind the sidebar and title strip, in either theme.
    m_windowChromeViewModel.setBackdrop(windowBackdropFor(m_settings.string(core::settings::keys::WindowBackdrop)));
    QObject::connect(&m_settings, &core::SettingsStore::changed, &m_windowChromeViewModel,
                     [this](const QString& key) {
                         if (key.isEmpty() || key == core::settings::keys::WindowBackdrop) {
                             m_windowChromeViewModel.setBackdrop(
                                 windowBackdropFor(m_settings.string(core::settings::keys::WindowBackdrop)));
                         }
                     });
    // The size and place it had when it last closed, in physical pixels;
    // the place only while the window can still be reached there.
    m_placementKeeper.restore(*window);
    // Files may have been put back meanwhile.
    QObject::connect(window, &QWindow::activeChanged, &m_missingFiles, [this, window]() {
        if (window->isActive()) {
            m_missingFiles.recheck();
        }
    });
    // Coming back to the window may be a reason to check the account library.
    QObject::connect(window, &QWindow::activeChanged, &m_syncScheduler, [this, window]() {
        if (window->isActive()) {
            m_syncScheduler.windowActivated();
        }
    });
#ifndef NDEBUG
    // For a review beside the player in use: never with the keyboard, and one pixel from the
    // edge of every screen, as a window wholly outside is not drawn. That place is not kept.
    if (QCoreApplication::arguments().contains(QStringLiteral("--unseen"))) {
        window->setFlag(Qt::WindowDoesNotAcceptFocus);
        window->setPosition(window->screen()->virtualGeometry().bottomRight());
        window->show();
        return true;
    }
#endif
    m_placementKeeper.follow(*window);
    if (m_placementKeeper.startsMaximized()) {
        window->showMaximized();
    } else {
        window->show();
    }
    return true;
}

void CompositionRoot::attachEngine(QQmlEngine& engine)
{
    // Before the theme resolves its font families.
    ui::FontLoader::loadBundledFonts();

    m_theme = engine.singletonInstance<ui::Theme*>("LastMusicPlayer", "Theme");
    // The saved theme and accent, before the first frame.
    m_themeBinding.attach(m_theme);
    m_ambient.setTheme(m_theme);
    // The engine takes ownership of the provider.
    engine.addImageProvider(QString(ui::CoverSource::ProviderId),
                            std::make_unique<ui::EmbeddedCoverImageProvider>().release());
    engine.addImageProvider(QString(ui::CoverSource::RemoteProviderId),
                            std::make_unique<ui::ArtworkImageProvider>(m_artwork).release());
    engine.addImageProvider(
        QString(ui::CoverSource::StationLogoProviderId),
        std::make_unique<ui::ArtworkImageProvider>(m_artwork, ui::CoverOutput::StationLogo).release());
    // Covers' colour washes, for CoverWash.qml: each provider's name + "-wash".
    engine.addImageProvider(QString(ui::CoverSource::ProviderId) + QStringLiteral("-wash"),
                            std::make_unique<ui::EmbeddedCoverImageProvider>(ui::CoverOutput::Wash).release());
    for (const QLatin1StringView provider :
         {ui::CoverSource::RemoteProviderId, ui::CoverSource::StationLogoProviderId}) {
        engine.addImageProvider(
            QString(provider) + QStringLiteral("-wash"),
            std::make_unique<ui::ArtworkImageProvider>(m_artwork, ui::CoverOutput::Wash).release());
    }
    engine.addImageProvider(QString(ui::PlaceholderArtImageProvider::ProviderId),
                            std::make_unique<ui::PlaceholderArtImageProvider>().release());

    m_reducedMotion = std::make_unique<platform::windows::WindowsReducedMotion>();
    QPointer<ui::Motion> motion =
        engine.singletonInstance<ui::Motion*>("LastMusicPlayer", "Motion");
    if (motion.isNull()) {
        return;
    }
    m_motion = motion;
    motion->setReduced(m_reducedMotion->reduced());
#ifndef NDEBUG
    // For reviewing screens on a display that does not draw (locked or off):
    // without motion every page shows at once.
    if (QCoreApplication::arguments().contains(QStringLiteral("--reduced-motion"))) {
        motion->setReduced(true);
        return;
    }
#endif
    // The engine owns Motion and is destroyed before this root, so the
    // guarded pointer is checked on every change.
    m_reducedMotion->setChangeHandler([motion](bool reduced) {
        if (motion) {
            motion->setReduced(reduced);
        }
    });
}

} // namespace lmp::app
