#pragma once

#include "core/account/AccountSessionState.h"
#include "core/addon/AddonAbility.h"
#include "core/mode/SourceMode.h"

#include <QMetaType>
#include <QObject>
#include <QStringList>

#include <optional>

namespace lmp::core::mode {

// What the mode rules need to know about the account.
struct ModeConditions {
    // The build has an account service to sign in to.
    bool accountServiceAvailable = false;
    account::AccountSessionState sessionState = account::AccountSessionState::SignedOut;
};

// Whether a mode can serve requests now, and so may be entered. LocalOnly and
// Addons always; Account with an account service and a session that is
// validated or offline.
[[nodiscard]] bool isSourceModeAvailable(SourceMode mode, const ModeConditions& conditions);

// Whether Radiometa has a place beside a source: beside the addons, and beside
// an account server the user chose (`accountServerFeatures` as in
// CapabilityInputs). The built-in service has stations of its own.
[[nodiscard]] bool isRadiometaOffered(SourceMode mode, const std::optional<QStringList>& accountServerFeatures);

// The state of this machine's network.
struct Connectivity {
    bool online = true;
    // The connection costs money per byte (fixed or variable cost, roaming
    // or over its data limit).
    bool metered = false;
};

struct CapabilityInputs {
    SourceMode mode = SourceMode::LocalOnly;
    ModeConditions conditions;
    // What a chosen account server lists (account::AccountServer::features);
    // nothing for the built-in service, which has every feature. Only read
    // in Account mode.
    std::optional<QStringList> accountServerFeatures;
    Connectivity connectivity;
    // The user keeps the Melometa addon on; only read in Addons mode.
    bool melometaEnabled = true;
    // The same for the Radiometa addon.
    bool radiometaEnabled = true;
    // What the user's addons that are switched on offer together; only read in
    // Addons mode.
    addon::AddonAbilities addonAbilities;
};

// What the user can do right now. Computed only by compute(); no other code
// compares the mode to decide what is offered. A row that is false hides or
// refuses that feature; per-item rules (is this song remote, is a setting on)
// stay with the feature.
struct Capabilities {
    Q_GADGET
    // Read in QML as App.capabilities.<row>.
    Q_PROPERTY(bool discoverMusic MEMBER discoverMusic FINAL)
    Q_PROPERTY(bool searchOnline MEMBER searchOnline FINAL)
    Q_PROPERTY(bool browseCatalogue MEMBER browseCatalogue FINAL)
    Q_PROPERTY(bool chooseRegion MEMBER chooseRegion FINAL)
    Q_PROPERTY(bool serverTakesCountry MEMBER serverTakesCountry FINAL)
    Q_PROPERTY(bool showCatalogueHome MEMBER showCatalogueHome FINAL)
    Q_PROPERTY(bool showLyrics MEMBER showLyrics FINAL)
    Q_PROPERTY(bool lookUpMissingDetails MEMBER lookUpMissingDetails FINAL)
    Q_PROPERTY(bool playRadio MEMBER playRadio FINAL)
    Q_PROPERTY(bool streamRemoteSongs MEMBER streamRemoteSongs FINAL)
    Q_PROPERTY(bool playAddonSongs MEMBER playAddonSongs FINAL)
    Q_PROPERTY(bool playRadiometa MEMBER playRadiometa FINAL)
    Q_PROPERTY(bool prepareUpcomingSongs MEMBER prepareUpcomingSongs FINAL)
    Q_PROPERTY(bool downloadSongs MEMBER downloadSongs FINAL)
    Q_PROPERTY(bool castToDevices MEMBER castToDevices FINAL)
    Q_PROPERTY(bool createShareLinks MEMBER createShareLinks FINAL)
    Q_PROPERTY(bool openOnlineArtistPages MEMBER openOnlineArtistPages FINAL)
    Q_PROPERTY(bool openOnlineAlbumPages MEMBER openOnlineAlbumPages FINAL)
    Q_PROPERTY(bool loadArtistPictures MEMBER loadArtistPictures FINAL)
    Q_PROPERTY(bool importFromLink MEMBER importFromLink FINAL)
    Q_PROPERTY(bool followArtistsOnServer MEMBER followArtistsOnServer FINAL)
    Q_PROPERTY(bool browseServerArtistList MEMBER browseServerArtistList FINAL)
    Q_PROPERTY(bool editServerPlaylists MEMBER editServerPlaylists FINAL)
    Q_PROPERTY(bool likeOnServer MEMBER likeOnServer FINAL)
    Q_PROPERTY(bool recordServerHistory MEMBER recordServerHistory FINAL)
    Q_PROPERTY(bool clearServerHistory MEMBER clearServerHistory FINAL)
    Q_PROPERTY(bool syncLibrary MEMBER syncLibrary FINAL)
    Q_PROPERTY(bool importLocalHistory MEMBER importLocalHistory FINAL)
    Q_PROPERTY(bool showAccountProfile MEMBER showAccountProfile FINAL)
    Q_PROPERTY(bool chooseLowQualityStreams MEMBER chooseLowQualityStreams FINAL)
    Q_PROPERTY(bool lowQualityOnThisConnection MEMBER lowQualityOnThisConnection FINAL)
    Q_PROPERTY(bool offerPlaybackSource MEMBER offerPlaybackSource FINAL)
    Q_PROPERTY(bool controlOtherDevices MEMBER controlOtherDevices FINAL)
    Q_PROPERTY(bool playPodcasts MEMBER playPodcasts FINAL)
    Q_PROPERTY(bool playStations MEMBER playStations FINAL)
    Q_PROPERTY(bool skipTalking MEMBER skipTalking FINAL)

public:
    // The addons' search, pages and Home lists, Melometa's among them.
    bool discoverMusic = false;
    // Search results from the account service or the addons, beside the
    // local ones.
    bool searchOnline = false;
    // Catalogue shelves, discovery, charts and catalogue pages.
    bool browseCatalogue = false;
    // Pick the catalogue region.
    bool chooseRegion = false;
    // The account's server answers for the country picked in this app, as
    // the addons do (melometa::HomeCountry).
    bool serverTakesCountry = false;
    // The catalogue section of Home.
    bool showCatalogueHome = false;
    bool showLyrics = false;
    // Look up covers and album names for music files that lack them, in the
    // background: never on a connection that costs money per byte.
    bool lookUpMissingDetails = false;
    // Keep playing related songs when the queue ends.
    bool playRadio = false;
    // Play songs that have no downloaded file.
    bool streamRemoteSongs = false;
    // Play what the user's addons offer themselves, also when none of them
    // plays any other song.
    bool playAddonSongs = false;
    // Play the stations of Radiometa, which come with no playback addon.
    bool playRadiometa = false;
    // Have the playback addon get the next songs ready.
    bool prepareUpcomingSongs = false;
    // Download remote songs for offline listening.
    bool downloadSongs = false;
    // Play to a Cast device: only account addresses may go to one, as an
    // addon's, or a music service's, can carry its key.
    bool castToDevices = false;
    // Links to songs, lists and artists, made by the account service.
    bool createShareLinks = false;
    // Artist and album pages from the remote source instead of the local
    // library.
    bool openOnlineArtistPages = false;
    bool openOnlineAlbumPages = false;
    // Artist pictures on artist pages.
    bool loadArtistPictures = false;
    // Import an album or playlist from a pasted link.
    bool importFromLink = false;
    // Account library kept on the service.
    bool followArtistsOnServer = false;
    bool browseServerArtistList = false;
    bool editServerPlaylists = false;
    bool likeOnServer = false;
    bool recordServerHistory = false;
    bool clearServerHistory = false;
    // History, likes, preferences and library synchronised with the service.
    bool syncLibrary = false;
    // Offer to bring the local listening history into the account.
    bool importLocalHistory = false;
    // The profile button shows the account's name and picture.
    bool showAccountProfile = false;
    // The data saver setting is offered.
    bool chooseLowQualityStreams = false;
    // Streams are asked for in low quality when that setting is on.
    bool lowQualityOnThisConnection = false;
    // The source finds songs it cannot play: playing one offers to choose
    // where songs should play from.
    bool offerPlaybackSource = false;
    // The live link to the account's other devices: see and control the one
    // that plays, and move playback between them. Needs a confirmed session
    // and a network.
    bool controlOtherDevices = false;
    bool playPodcasts = false;
    // Live radio stations.
    bool playStations = false;
    // Skip the parts of a video that are no music.
    bool skipTalking = false;

    [[nodiscard]] static Capabilities compute(const CapabilityInputs& inputs);

    friend bool operator==(const Capabilities&, const Capabilities&) = default;
};

} // namespace lmp::core::mode

Q_DECLARE_METATYPE(lmp::core::mode::Capabilities)
