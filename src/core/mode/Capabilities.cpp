#include "core/mode/Capabilities.h"

#include "core/account/AccountServer.h"
#include "core/provider/ProviderClient.h"

#include <QLatin1StringView>

namespace lmp::core::mode {

namespace {

using account::AccountSessionState;

// Validated and offline sessions both count: the offline one still has its
// owner and the cached library that belongs to it.
[[nodiscard]] bool hasSignedInSession(AccountSessionState state)
{
    return state == AccountSessionState::Validated || state == AccountSessionState::Offline;
}

} // namespace

bool isSourceModeAvailable(SourceMode mode, const ModeConditions& conditions)
{
    switch (mode) {
    case SourceMode::Account:
        return conditions.accountServiceAvailable && hasSignedInSession(conditions.sessionState);
    case SourceMode::ApiKey:
        return conditions.providerConfigured;
    case SourceMode::Addons:
    case SourceMode::LocalOnly:
        break;
    }
    return true;
}

bool isSourceModeSelectable(SourceMode mode, const ModeConditions& conditions)
{
    return mode == SourceMode::ApiKey || isSourceModeAvailable(mode, conditions);
}

Capabilities Capabilities::compute(const CapabilityInputs& inputs)
{
    const bool available = isSourceModeAvailable(inputs.mode, inputs.conditions);
    const bool account = inputs.mode == SourceMode::Account && available;
    const bool provider = inputs.mode == SourceMode::ApiKey && available;
    const bool remote = account || provider;
    const bool addons = inputs.mode == SourceMode::Addons;
    const bool addonPlays = addons && inputs.playbackAddonReady;
    // Finds music in public databases; plays none of it.
    const bool melometa = addons && inputs.melometaEnabled;
    // Background sync and the history offer need a session the service has
    // just confirmed; an offline one would only record failures.
    const bool accountValidated = account && inputs.conditions.sessionState == AccountSessionState::Validated;
    const bool online = inputs.connectivity.online;

    // The built-in service has every optional feature; a chosen server only
    // those it lists (account::features).
    const auto offers = [&inputs](QLatin1StringView feature) {
        return !inputs.accountServerFeatures || inputs.accountServerFeatures->contains(feature);
    };
    const bool catalogue = account && offers(core::account::features::Catalog);
    const bool accountSearch = account && (offers(core::account::features::Search) || catalogue);

    Capabilities result;
    result.discoverMusic = melometa;
    result.searchOnline = provider || accountSearch || melometa;
    result.browseCatalogue = catalogue;
    // A chosen server's catalogue is its own library, with no regions to pick.
    result.chooseRegion = catalogue && !inputs.accountServerFeatures;
    result.showCatalogueHome = catalogue;
    result.showOnlineMixes = provider || accountSearch;
    result.showLyrics = provider || (account && offers(core::account::features::Lyrics)) || melometa;
    result.lookUpMissingDetails = melometa && online && !inputs.connectivity.metered;
    // Without a network a stream can only fail; downloaded songs still play.
    // Radio asks for related songs and falls back to search.
    result.playRadio = (provider || (account && (offers(core::account::features::Related) || accountSearch))) && online;
    result.streamRemoteSongs = (remote || addonPlays) && online;
    result.prefetchUpcomingSongs = provider && online;
    result.prepareUpcomingSongs = addonPlays && online;
    result.downloadSongs = remote;
    result.castToDevices = account;
    result.createShareLinks = account && offers(core::account::features::Shares);
    // The account service always has these pages; a provider only when its
    // status answer lists them.
    result.openOnlineArtistPages =
        catalogue || melometa
        || (provider && inputs.providerCapabilities.contains(provider::ArtistDetailCapability));
    result.openOnlineAlbumPages =
        catalogue || melometa
        || (provider && inputs.providerCapabilities.contains(provider::AlbumDetailCapability));
    result.loadArtistPictures = remote || melometa;
    result.importFromLink = provider || (account && offers(core::account::features::Import));
    result.followArtistsOnServer = account && offers(core::account::features::Artists);
    result.browseServerArtistList = account && offers(core::account::features::Artists);
    result.editServerPlaylists = account;
    result.likeOnServer = account;
    result.recordServerHistory = account;
    result.syncLibrary = accountValidated;
    result.importLocalHistory = accountValidated;
    // The cached profile is the one the user last signed in as, also in a
    // build that cannot reach the service.
    result.showAccountProfile =
        inputs.mode == SourceMode::Account && hasSignedInSession(inputs.conditions.sessionState);
    result.lookUpPresenceArtwork = provider;
    result.chooseLowQualityStreams = account;
    result.lowQualityOnThisConnection = account && inputs.connectivity.metered;
    // Also with Melometa off: its songs may be in the library.
    result.offerPlaybackSource = addons && !addonPlays;
    result.controlOtherDevices = accountValidated && online && offers(core::account::features::Connect);
    return result;
}

} // namespace lmp::core::mode
