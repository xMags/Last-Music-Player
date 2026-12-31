#pragma once

#include <QLatin1StringView>
#include <QString>

// Every key of Settings.json. Installed versions read and write the same file,
// so the names and the JSON type of each value must never change. No other
// file spells a key as a literal; dynamic keys have a function here.
namespace lmp::core::settings::keys {

// number, 1. Inserted on load when missing.
inline constexpr QLatin1StringView SchemaVersion{"SchemaVersion"};

// number 0 to 1, default 0.7. A stored 0 is reset to 0.7 at launch.
inline constexpr QLatin1StringView Volume{"Volume"};
// string "System", "Light" or "Dark", default "System".
inline constexpr QLatin1StringView Theme{"Theme"};
// string "#AARRGGBB", default "#FF0097B2".
inline constexpr QLatin1StringView AccentColor{"AccentColor"};
// string "Solid", "Mica" or "Acrylic", default "Solid". The material behind
// the window's sidebar and title strip.
inline constexpr QLatin1StringView WindowBackdrop{"WindowBackdrop"};
// bool, default true. Gapless preference.
inline constexpr QLatin1StringView Gapless{"Gapless"};
// bool, default false. Ask for lower quality streams on metered links.
inline constexpr QLatin1StringView DataSaver{"DataSaver"};
// bool, default true. Keep playing related songs when the queue ends.
inline constexpr QLatin1StringView Autoplay{"Autoplay"};
// bool, default false. Play loud and quiet songs at about the same level.
inline constexpr QLatin1StringView EvenVolume{"EvenVolume"};
// number, default 1. How fast podcast episodes play (core::PodcastSpeed).
// Added by this version.
inline constexpr QLatin1StringView PodcastSpeed{"PodcastSpeed"};
// bool, default true. Pass over talking in videos.
inline constexpr QLatin1StringView SkipTalking{"SkipTalking"};
// bool, default false.
inline constexpr QLatin1StringView ShuffleEnabled{"ShuffleEnabled"};
// number 0 (off), 1 (all) or 2 (one), default 0.
inline constexpr QLatin1StringView RepeatMode{"RepeatMode"};
// bool, default true. Cover art on the player bar.
inline constexpr QLatin1StringView ShowAlbumArt{"ShowAlbumArt"};
// bool, default false. The playing song's cover as wide as the queue panel.
inline constexpr QLatin1StringView LargeQueueCover{"LargeQueueCover"};
// bool, default true. The system media controls.
inline constexpr QLatin1StringView WindowsMediaControls{"WindowsMediaControls"};
// bool, default false. Rich presence in the chat app.
inline constexpr QLatin1StringView DiscordPresence{"DiscordPresence"};
// How the Discord card looks and when it shows (core/presence/PresenceCard).
inline constexpr QLatin1StringView DiscordShowSong{"DiscordShowSong"};
inline constexpr QLatin1StringView DiscordLayout{"DiscordLayout"};
inline constexpr QLatin1StringView DiscordWhenPaused{"DiscordWhenPaused"};
inline constexpr QLatin1StringView DiscordShowCastDevice{"DiscordShowCastDevice"};
inline constexpr QLatin1StringView DiscordSnoozeUntil{"DiscordSnoozeUntil"};
// string, made on first use: this PC's id on the account's device link
// (8 to 64 of A-Z, a-z, 0-9, "_" and "-").
inline constexpr QLatin1StringView ConnectDeviceId{"ConnectDeviceId"};
// number, default 0: 0 minimises to the tray, 1 quits.
inline constexpr QLatin1StringView CloseBehavior{"CloseBehavior"};
// string, default "" (the system default output).
inline constexpr QLatin1StringView OutputDeviceId{"OutputDeviceId"};
// number. Mapped but never written in practice.
inline constexpr QLatin1StringView OutputDeviceIndex{"OutputDeviceIndex"};
// number in dB, default 0, clamped to -12 to 0.
inline constexpr QLatin1StringView EqPreamp{"EqPreamp"};
// The number of equaliser bands; see eqBand().
inline constexpr int EqBandCount = 10;
// string of comma-separated extensions, default DefaultScanFormats.
inline constexpr QLatin1StringView ScanFormats{"ScanFormats"};
// Every format Settings offers, in the order it shows them.
inline constexpr QLatin1StringView DefaultScanFormats{".mp3,.flac,.wav,.m4a,.aac,.ogg,.opus,.wma"};
// boolean, default true. Whether a scan also finds the formats the app
// decodes itself (core/decoding/OwnFormats).
inline constexpr QLatin1StringView ScanOtherFormats{"ScanOtherFormats"};
// boolean, default false. Whether a scan also finds videos, to play their sound.
inline constexpr QLatin1StringView ScanVideos{"ScanVideos"};
// string, default "". The music folder.
inline constexpr QLatin1StringView MusicLibraryPath{"MusicLibraryPath"};
// string, default "". The name typed in Settings.
inline constexpr QLatin1StringView UserDisplayName{"UserDisplayName"};
// numbers in physical pixels; defaults 0, 0, INT_MIN, INT_MIN. Saved only for
// a window of at least 800 x 600 that is not minimised.
inline constexpr QLatin1StringView WindowWidth{"WindowWidth"};
inline constexpr QLatin1StringView WindowHeight{"WindowHeight"};
inline constexpr QLatin1StringView WindowX{"WindowX"};
inline constexpr QLatin1StringView WindowY{"WindowY"};
// string "LocalOnly", "Account" or "Addons"; "LocalOnly" until the first-start
// page shows. LocalOnly is the user's "Only play music on this PC".
// Earlier versions also stored "ApiKey" (ModeService replaces it).
inline constexpr QLatin1StringView RemoteAccessMode{"RemoteAccessMode"};
// strings earlier versions stored for a music server reached with an API key:
// its address and, in the oldest ones, the key. Only removed (RetiredApiKey.h).
inline constexpr QLatin1StringView ProviderBaseUrl{"ProviderBaseUrl"};
inline constexpr QLatin1StringView ProviderApiKey{"ProviderApiKey"};
// string of two lowercase letters, default "in". The catalogue region.
inline constexpr QLatin1StringView CatalogStorefront{"CatalogStorefront"};
// bool, default true: the Melometa addon is on. Added by this version.
inline constexpr QLatin1StringView MelometaEnabled{"MelometaEnabled"};
// bool, default true: the Radiometa addon is on. Added by this version.
inline constexpr QLatin1StringView RadiometaEnabled{"RadiometaEnabled"};
// string, default "" (the country of the internet connection): two lowercase
// letters, or "world". Whose artists Melometa's Home shows. Added by this
// version.
inline constexpr QLatin1StringView MelometaCountry{"MelometaCountry"};
// string of two lowercase letters, default "" (not known). The country the
// internet connection was last found in. Added by this version.
inline constexpr QLatin1StringView MelometaLocation{"MelometaLocation"};
// bool, default true. Look up covers and album names for music files that
// lack them, while Melometa is in use. Added by this version.
inline constexpr QLatin1StringView FindMissingDetails{"FindMissingDetails"};
// string, default "". The playback addons, a JSON array of {id, name,
// address, enabled, abilities, logo} in the order they are asked; their keys are
// in the credential store. Added by this version.
inline constexpr QLatin1StringView PlaybackAddons{"PlaybackAddons"};
// string, newline-separated, with backslash and newline escaped. Default "".
// Only read, until there is a RecentlySearched.
inline constexpr QLatin1StringView RecentSearches{"RecentSearches"};
// string, a JSON array of the searches, songs and pages under the search box
// (RecentSearches). Added by this version.
inline constexpr QLatin1StringView RecentlySearched{"RecentlySearched"};
// string tag, default "grid".
inline constexpr QLatin1StringView BrowseResultView{"BrowseResultView"};
// string "Comfortable" or "Compact", default "Comfortable".
inline constexpr QLatin1StringView LibraryDetailDensity{"LibraryDetailDensity"};
// string "lyrics", "queue" or "none", default "lyrics". The side panel of the
// full-screen player; "none" hides it. Added by this version.
inline constexpr QLatin1StringView FullscreenPanel{"FullscreenPanel"};
// string "grid" or "list", default "grid". How every song list is laid out.
// Added by this version.
inline constexpr QLatin1StringView TrackView{"TrackView"};
// bool, default false. The window was maximised; the frame above is then
// the size it restores to. Added by this version.
inline constexpr QLatin1StringView WindowMaximized{"WindowMaximized"};
// string "queue", "lyrics" or empty, default empty. What the side panel had
// open. Added by this version.
inline constexpr QLatin1StringView SidePanel{"SidePanel"};
// string "queue" or "history", default "queue". The tab of the side panel's
// queue. Added by this version.
inline constexpr QLatin1StringView QueueRailTab{"QueueRailTab"};
// string, default "recent": "recent", "artists", "albums", "songs"
// or "playlists". The Library page last opened. Added by this version.
inline constexpr QLatin1StringView LibraryTab{"LibraryTab"};
// string "DateAdded", "Title" or "Artist", default "DateAdded". Library's
// Albums sort. Added by this version.
inline constexpr QLatin1StringView LibraryAlbumsSort{"LibraryAlbumsSort"};
// string "Title" or "SongCount", default "Title". Library's Artists sort.
// Added by this version.
inline constexpr QLatin1StringView LibraryArtistsSort{"LibraryArtistsSort"};
// string "DateAdded", "Title", "Artist", "Album", "Genre", "Duration",
// "MostPlayed" or "Liked", default "DateAdded". Library's Songs sort. Added by
// this version.
inline constexpr QLatin1StringView LibrarySongsSort{"LibrarySongsSort"};
// bool, default false. The Songs sort runs the other way round. Added by this
// version.
inline constexpr QLatin1StringView LibrarySongsReversed{"LibrarySongsReversed"};
// bool, default false. Library's Songs as covers instead of a table. Added by
// this version.
inline constexpr QLatin1StringView LibrarySongsCovers{"LibrarySongsCovers"};
// string, "all" (default), "files" or "downloads". Which songs Library's Songs
// lists. Added by this version.
inline constexpr QLatin1StringView LibrarySongsShown{"LibrarySongsShown"};
// bool, default true. The sidebar shows Library's pages, and the playlists.
// Added by this version.
inline constexpr QLatin1StringView SidebarLibraryOpen{"SidebarLibraryOpen"};
inline constexpr QLatin1StringView SidebarPlaylistsOpen{"SidebarPlaylistsOpen"};
// bool, default false. Shows below each line of lyrics how it is said. Added by
// this version.
inline constexpr QLatin1StringView LyricsPronunciation{"LyricsPronunciation"};
// string, default "songs": "songs", "albums", "artists" or "playlists". The
// Downloads list last chosen. Added by this version.
inline constexpr QLatin1StringView OfflineTab{"OfflineTab"};
// string "default", "followed" or "all", default "default". Which account
// artists Library's Artists tab lists. Added by this version.
inline constexpr QLatin1StringView AccountArtistsView{"AccountArtistsView"};
// bool, default false. The one-time move of the old home history into the database.
inline constexpr QLatin1StringView LegacyHomeHistoryMigrated{"LegacyHomeHistoryMigrated"};
// string, default "" (as Windows). The language of the app's own texts, a code
// of language::appLanguages. Added by this version.
inline constexpr QLatin1StringView AppLanguage{"AppLanguage"};
// string (JSON), default "". The account server the user chose by address
// (account::serializeAccountServer); empty for the service built into the app.
inline constexpr QLatin1StringView AccountServer{"AccountServer"};
// strings, default "". The cached account profile, for signing back in offline.
inline constexpr QLatin1StringView AccountOwnerHint{"AccountOwnerHint"};
inline constexpr QLatin1StringView AccountDisplayNameHint{"AccountDisplayNameHint"};
inline constexpr QLatin1StringView AccountUsernameHint{"AccountUsernameHint"};
inline constexpr QLatin1StringView AccountPlanHint{"AccountPlanHint"};
// string, default "". Marks a sign-out clean-up that did not finish.
inline constexpr QLatin1StringView PendingAccountCleanupOwnerId{"PendingAccountCleanupOwnerId"};
// string, default "" (the Offline folder).
inline constexpr QLatin1StringView DownloadFolder{"DownloadFolder"};
// bool, default true. Avoid metered networks.
inline constexpr QLatin1StringView DownloadOnlyOnWifi{"DownloadOnlyOnWifi"};
// bool, default false. Download songs when they are liked.
inline constexpr QLatin1StringView AutoDownloadLiked{"AutoDownloadLiked"};
// bool, default false.
inline constexpr QLatin1StringView DownloadOnBattery{"DownloadOnBattery"};
// bool, default false. Download recently played songs.
inline constexpr QLatin1StringView KeepRecentOffline{"KeepRecentOffline"};

// number in dB, default 0. "EqBand0" to "EqBand9".
[[nodiscard]] inline QString eqBand(int band)
{
    return QStringLiteral("EqBand%1").arg(band);
}

} // namespace lmp::core::settings::keys
