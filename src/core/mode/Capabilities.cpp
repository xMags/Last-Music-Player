#include "core/mode/Capabilities.h"

#include "core/account/AccountServer.h"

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
    case SourceMode::Addons:
    case SourceMode::LocalOnly:
        break;
    }
    return true;
}

bool isRadiometaOffered(SourceMode mode, const std::optional<QStringList>& accountServerFeatures)
{
    return mode == SourceMode::Addons || (mode == SourceMode::Account && accountServerFeatures);
}

Capabilities Capabilities::compute(const CapabilityInputs& inputs)
{
    const bool available = isSourceModeAvailable(inputs.mode, inputs.conditions);
    const bool account = inputs.mode == SourceMode::Account && available;
    const bool addons = inputs.mode == SourceMode::Addons;
    // Finds music in public databases; plays none of it.
    const bool melometa = addons && inputs.melometaEnabled;
    // Finds live radio and plays it, but nothing else.
    const bool radiometa =
        available && isRadiometaOffered(inputs.mode, inputs.accountServerFeatures) && inputs.radiometaEnabled;
    const auto addonHas = [addons, &inputs](addon::AddonAbility ability) {
        return addons && inputs.addonAbilities.testFlag(ability);
    };
    // Plays any song; without it an addon plays only what it offers itself.
    const bool addonPlays = addonHas(addon::AddonAbility::Match);
    const bool addonSearch = addonHas(addon::AddonAbility::Search);
    const bool addonPages = addonHas(addon::AddonAbility::Pages);
    // Background sync and the history offer need a session the service has
    // just confirmed; an offline one would only record failures.
    const bool accountValidated = account && inputs.conditions.sessionState == AccountSessionState::Validated;
    const bool online = inputs.connectivity.online;

    // The built-in service has every optional feature; a chosen server only
    // those it lists (account::features).
    const auto offers = [&inputs](QLatin1StringView feature) {
        return !inputs.accountServerFeatures || inputs.accountServerFeatures->contains(feature);
    };
    // What only a chosen server can have.
    const auto serverLists = [account, &inputs](QLatin1StringView feature) {
        return account && inputs.accountServerFeatures && inputs.accountServerFeatures->contains(feature);
    };
    const bool plainFiles = serverLists(core::account::features::DirectFiles);
    const bool catalogue = account && offers(core::account::features::Catalog);
    const bool accountSearch = account && (offers(core::account::features::Search) || catalogue);

    Capabilities result;
    result.discoverMusic = melometa || addonSearch || addonPages || addonHas(addon::AddonAbility::HomeRows)
        || addonHas(addon::AddonAbility::Moods);
    result.searchOnline = accountSearch || melometa || addonSearch;
    result.browseCatalogue = catalogue;
    // A chosen server's catalogue is its own library, with no regions to pick.
    result.chooseRegion = catalogue && !inputs.accountServerFeatures;
    result.serverTakesCountry = serverLists(core::account::features::Countries);
    result.showCatalogueHome = catalogue;
    result.showLyrics = (account && offers(core::account::features::Lyrics)) || melometa
        || addonHas(addon::AddonAbility::Lyrics);
    result.lookUpMissingDetails = melometa && online && !inputs.connectivity.metered;
    // Without a network a stream can only fail; downloaded songs still play.
    // Radio asks for related songs and falls back to search.
    const bool accountRadio = account && (offers(core::account::features::Related) || accountSearch);
    result.playRadio = (accountRadio || addonHas(addon::AddonAbility::Radio)) && online;
    result.streamRemoteSongs = (account || addonPlays) && online;
    result.playAddonSongs = addonHas(addon::AddonAbility::Stream) && online;
    result.playRadiometa = radiometa && online;
    result.prepareUpcomingSongs = (addonPlays || addonHas(addon::AddonAbility::Prepare)) && online;
    result.downloadSongs = account || addonHas(addon::AddonAbility::Download);
    result.castToDevices = account && !plainFiles;
    result.createShareLinks = account && offers(core::account::features::Shares);
    result.openOnlineArtistPages = catalogue || melometa || addonPages;
    result.openOnlineAlbumPages = catalogue || melometa || addonPages;
    result.loadArtistPictures = account || melometa || addonPages;
    result.importFromLink = (account && offers(core::account::features::Import))
        || addonHas(addon::AddonAbility::Import);
    result.followArtistsOnServer = account && offers(core::account::features::Artists);
    result.browseServerArtistList = account && offers(core::account::features::Artists);
    result.editServerPlaylists = account;
    result.likeOnServer = account;
    result.recordServerHistory = account;
    result.clearServerHistory = account && !serverLists(core::account::features::LastingHistory);
    result.syncLibrary = accountValidated;
    result.importLocalHistory = accountValidated;
    // The cached profile is the one the user last signed in as, also in a
    // build that cannot reach the service.
    result.showAccountProfile =
        inputs.mode == SourceMode::Account && hasSignedInSession(inputs.conditions.sessionState);
    result.chooseLowQualityStreams = account && !plainFiles;
    result.lowQualityOnThisConnection = result.chooseLowQualityStreams && inputs.connectivity.metered;
    // Also with Melometa off: its songs may be in the library.
    result.offerPlaybackSource = addons && !addonPlays;
    result.controlOtherDevices = accountValidated && online && offers(core::account::features::Connect);
    result.playPodcasts =
        addonHas(addon::AddonAbility::Podcasts) || (account && offers(core::account::features::Podcasts));
    result.playStations = radiometa || addonHas(addon::AddonAbility::Stations)
        || (account && offers(core::account::features::Stations));
    result.skipTalking = addonHas(addon::AddonAbility::Skips) || serverLists(core::account::features::Skips);
    return result;
}

} // namespace lmp::core::mode
