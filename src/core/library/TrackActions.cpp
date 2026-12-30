#include "core/library/TrackActions.h"

#include "core/library/LikedIndex.h"

#include "core/remote/TrackJson.h"

#include "core/account/AccountLibraryEditor.h"
#include "core/addon/AddonItemIdentity.h"
#include "core/addon/AddonSongIdentity.h"

#include <algorithm>
#include <optional>

#include "core/db/CollectionRepository.h"
#include "core/db/GroupQueries.h"
#include "core/db/TrackRepository.h"
#include "core/library/MissingFiles.h"
#include "core/library/UserDataOperationGate.h"
#include "core/melometa/MelometaIds.h"
#include "core/melometa/MelometaItems.h"
#include "core/mode/Capabilities.h"
#include "core/mode/ModeService.h"
#include "core/mode/SourceMode.h"
#include "core/model/CatalogSourceKey.h"
#include "core/net/RemoteUrlPolicy.h"
#include "core/playback/PlayerController.h"
#include "core/radiometa/StationOwner.h"
#include "core/stations/SavedStations.h"

namespace lmp::core {

namespace {

// Whether Melometa found the song and named the page's `id`, so that the page
// can be asked for.
[[nodiscard]] bool melometaKnows(const Track& track, const QString& id)
{
    return track.isRemote() && track.sourceTag == melometa::MelometaTag && melometa::isMusicBrainzId(id.trimmed());
}

} // namespace

TrackActions::TrackActions(const Dependencies& dependencies, QObject* parent)
    : QObject(parent)
    , m_player(dependencies.player)
    , m_tracks(dependencies.tracks)
    , m_collections(dependencies.collections)
    , m_groups(dependencies.groups)
    , m_mode(dependencies.mode)
    , m_gate(dependencies.gate)
    , m_account(dependencies.account)
    , m_savedStations(dependencies.savedStations)
    , m_missingFiles(dependencies.missingFiles)
{
    if (m_account != nullptr) {
        // Account edits finish later; the views follow their results.
        connect(m_account, &account::AccountLibraryEditor::playlistsChanged, this, &TrackActions::playlistsChanged);
        connect(m_account, &account::AccountLibraryEditor::playlistChanged, this, &TrackActions::playlistChanged);
    }
    if (m_savedStations != nullptr) {
        connect(m_savedStations, &stations::SavedStations::changed, this,
                [this](const db::SavedStation& saved, bool isSaved) {
                    emit likedChanged(catalogSourceKey(saved.station), isSaved);
                    emit savedStationsChanged();
                });
    }
}

bool TrackActions::canPlay(const Track& track) const
{
    if (track.unavailable) {
        return false;
    }
    if (!track.isRemote()) {
        return true;
    }
    const mode::Capabilities can = m_mode.capabilities();
    if (radiometa::isForRadiometa(track, m_mode)) {
        return can.playRadiometa;
    }
    return can.streamRemoteSongs || (can.playAddonSongs && addon::isAddonSong(track));
}

bool TrackActions::needsPlaybackSource(const Track& track) const
{
    // No playback source of the user's would play a station that waits for Radiometa.
    const bool couldPlay = track.isRemote() && !track.unavailable && !radiometa::isForRadiometa(track, m_mode);
    return couldPlay && !canPlay(track) && asksForPlaybackSource();
}

bool TrackActions::asksForPlaybackSource() const
{
    return m_mode.capabilities().offerPlaybackSource;
}

void TrackActions::reportUnplayable(const QList<Track>& tracks)
{
    const auto needsSource = [this](const Track& track) { return needsPlaybackSource(track); };
    if (std::any_of(tracks.cbegin(), tracks.cend(), needsSource)) {
        emit playbackSourceNeeded();
        return;
    }
    const auto gone = std::find_if(tracks.cbegin(), tracks.cend(), [this](const Track& track) {
        return m_missingFiles != nullptr && m_missingFiles->contains(track);
    });
    if (gone != tracks.cend()) {
        emit fileMissing(*gone);
    }
}

bool TrackActions::isFileGone(const Track& track) const
{
    return m_missingFiles != nullptr && m_missingFiles->check(track);
}

bool TrackActions::refuses(const Track& track)
{
    if (!canPlay(track)) {
        reportUnplayable({track});
        return true;
    }
    if (isFileGone(track)) {
        emit fileMissing(track);
        return true;
    }
    return false;
}

QList<Track> TrackActions::withoutMissing(const QList<Track>& tracks) const
{
    QList<Track> list = tracks;
    if (m_missingFiles != nullptr) {
        list.removeIf([this](const Track& track) { return m_missingFiles->contains(track); });
    }
    return list;
}

bool TrackActions::canStartMix(const Track& track) const
{
    return canPlay(track) && track.isRemote() && !addon::isBroadcast(track) && m_mode.capabilities().playRadio;
}

void TrackActions::startMix(const Track& track)
{
    if (canStartMix(track)) {
        emit mixRequested(track);
    }
}

bool TrackActions::canShare(const Track& track) const
{
    return m_mode.capabilities().createShareLinks && !addon::isBroadcast(track)
        && !remote::track_json::accountTrackJson(track).isEmpty();
}

void TrackActions::share(const Track& track)
{
    if (canShare(track)) {
        emit shareRequested(track);
        return;
    }
    // Said, not silently dropped: a share link is an account's, and only
    // for a song the account knows.
    emit shareRefused(m_mode.capabilities().createShareLinks
                          ? tr("Only songs from your account can be shared. This one is a file on this PC.")
                          : tr("Sign in to your account to share songs."));
}

bool TrackActions::isServiceBroadcast(const Track& track) const
{
    return m_mode.builtInServiceSelected() && addon::isBroadcast(track);
}

TrackActions::PageSource TrackActions::artistPageSource(const Track& track) const
{
    if (isServiceBroadcast(track)) {
        return PageSource::Library;
    }
    if (track.origin == QLatin1StringView("account")) {
        return PageSource::Catalogue;
    }
    if (m_mode.mode() == mode::SourceMode::Addons) {
        const QString& primary = track.primaryArtistCatalogId;
        const bool hasPage = addon::isAddonSong(track)
            ? m_mode.playbackAddonOffers(addon::AddonAbility::Pages) && addon::addonArtistOf(track).has_value()
            : m_mode.melometaInUse() && melometaKnows(track, primary.isEmpty() ? track.artistCatalogId : primary);
        return hasPage ? PageSource::Provider : PageSource::Library;
    }
    return PageSource::Library;
}

TrackActions::PageSource TrackActions::albumPageSource(const Track& track) const
{
    if (isServiceBroadcast(track)) {
        return addon::addonAlbumOf(track) ? PageSource::Provider : PageSource::Library;
    }
    if (track.origin == QLatin1StringView("account")) {
        return PageSource::Catalogue;
    }
    if (m_mode.mode() == mode::SourceMode::Addons) {
        const addon::AddonAbility needed =
            addon::isEpisode(track) ? addon::AddonAbility::Podcasts : addon::AddonAbility::Pages;
        const bool hasPage = addon::isAddonSong(track)
            ? m_mode.playbackAddonOffers(needed) && addon::addonAlbumOf(track).has_value()
            : m_mode.melometaInUse() && melometaKnows(track, track.albumCatalogId);
        return hasPage ? PageSource::Provider : PageSource::Library;
    }
    return PageSource::Library;
}

bool TrackActions::canOpenArtist(const Track& track) const
{
    return artistPageSource(track) != PageSource::Library || libraryHasPageOf(track);
}

bool TrackActions::canOpenAlbum(const Track& track) const
{
    return albumPageSource(track) != PageSource::Library || libraryHasPageOf(track);
}

bool TrackActions::libraryHasPageOf(const Track& track) const
{
    // Neither is part of anybody's music.
    if (addon::isBroadcast(track)) {
        return false;
    }
    if (addon::isAddonSong(track)) {
        return m_mode.mode() == mode::SourceMode::Addons && track.rowId > 0;
    }
    return !m_mode.capabilities().discoverMusic || !track.isRemote() || track.rowId > 0;
}

bool TrackActions::canKeep(const Track& track) const
{
    if (catalogSourceKey(track).isEmpty()) {
        return false;
    }
    // An account song's likes and playlists live on the service.
    if (track.isRemote() && m_mode.accountSelected()) {
        return m_account != nullptr && m_account->handles(track);
    }
    return true;
}

bool TrackActions::play(const Track& track, const QList<Track>& context)
{
    if (refuses(track)) {
        return false;
    }
    if (context.isEmpty()) {
        m_player.playTrack(track);
    } else {
        // Songs that wait for a source would interrupt the list.
        m_player.playInContext(track, asksForPlaybackSource() ? playable(context) : withoutMissing(context));
    }
    return true;
}

bool TrackActions::playNext(const Track& track)
{
    if (refuses(track)) {
        return false;
    }
    m_player.playNext({track});
    emit queued(track);
    return true;
}

bool TrackActions::addToQueue(const Track& track)
{
    if (refuses(track)) {
        return false;
    }
    m_player.addToQueue({track});
    emit queued(track);
    return true;
}

QList<Track> TrackActions::playable(const QList<Track>& tracks) const
{
    QList<Track> list = withoutMissing(tracks);
    list.removeIf([this](const Track& track) { return !canPlay(track); });
    return list;
}

bool TrackActions::playList(const QList<Track>& tracks)
{
    const auto plays = [this](const Track& track) { return canPlay(track) && !isFileGone(track); };
    const auto first = std::find_if(tracks.cbegin(), tracks.cend(), plays);
    if (first == tracks.cend()) {
        reportUnplayable(tracks);
        return false;
    }
    return play(*first, tracks);
}

bool TrackActions::playAllNext(const QList<Track>& tracks)
{
    const QList<Track> list = playable(tracks);
    if (list.isEmpty()) {
        reportUnplayable(tracks);
        return false;
    }
    // Each goes right after the current song, so the list goes in backwards.
    for (auto it = list.crbegin(); it != list.crend(); ++it) {
        playNext(*it);
    }
    return true;
}

bool TrackActions::shufflePlay(const QList<Track>& tracks)
{
    const QList<Track> list = playable(tracks);
    if (list.isEmpty()) {
        reportUnplayable(tracks);
        return false;
    }
    m_player.shuffleAndPlay(list);
    return true;
}

bool TrackActions::addAllToQueue(const QList<Track>& tracks)
{
    const QList<Track> list = playable(tracks);
    if (list.isEmpty()) {
        reportUnplayable(tracks);
        return false;
    }
    m_player.addToQueue(list);
    return true;
}

QList<qint64> TrackActions::rowIds(const QList<Track>& tracks)
{
    QList<qint64> ids;
    ids.reserve(tracks.size());
    for (const Track& track : tracks) {
        if (track.rowId <= 0) {
            return {};
        }
        ids.append(track.rowId);
    }
    return ids;
}

Result<void> TrackActions::removeAllFromPlaylist(const QList<Track>& tracks, const QString& playlistKey)
{
    if (account::AccountLibraryEditor::isAccountPlaylistKey(playlistKey)) {
        if (m_account == nullptr || !m_account->isActive() || tracks.isEmpty()) {
            return Failure::of(FailureKind::NotAvailable);
        }
        (void)m_account->removeFromPlaylist(playlistKey, tracks);
        return Result<void>::success();
    }
    const QList<qint64> ids = rowIds(tracks);
    if (playlistKey.isEmpty() || ids.isEmpty()) {
        return Failure::of(FailureKind::NotAvailable);
    }
    const std::optional<UserDataOperationGate::Lease> lease = m_gate.tryEnter();
    if (!lease) {
        return Failure::of(FailureKind::Cancelled, QStringLiteral("User data is being cleaned up"));
    }
    const Result<void> removed = m_collections.removeTracksFromPlaylist(playlistKey, ids);
    if (removed) {
        emit playlistChanged(playlistKey);
    }
    return removed;
}

Result<void> TrackActions::moveToPlaylist(const QList<Track>& tracks, const QString& fromKey, const QString& toKey)
{
    // Between the service and this PC a move would be two edits in two
    // places that cannot fail together; it is not offered.
    if (account::AccountLibraryEditor::isAccountPlaylistKey(fromKey)
        || account::AccountLibraryEditor::isAccountPlaylistKey(toKey)) {
        return Failure::of(FailureKind::NotAvailable, QStringLiteral("account playlists do not move songs"));
    }
    const QList<qint64> ids = rowIds(tracks);
    if (fromKey.isEmpty() || toKey.isEmpty() || fromKey == toKey || ids.isEmpty()) {
        return Failure::of(FailureKind::NotAvailable);
    }
    const std::optional<UserDataOperationGate::Lease> lease = m_gate.tryEnter();
    if (!lease) {
        return Failure::of(FailureKind::Cancelled, QStringLiteral("User data is being cleaned up"));
    }
    const Result<void> moved = m_collections.moveTracksBetweenPlaylists(fromKey, toKey, ids);
    if (moved) {
        emit playlistChanged(fromKey);
        emit playlistChanged(toKey);
    }
    return moved;
}

Result<void> TrackActions::reorderPlaylist(const QString& playlistKey, const QList<Track>& tracks)
{
    if (account::AccountLibraryEditor::isAccountPlaylistKey(playlistKey)) {
        if (m_account == nullptr || !m_account->isActive() || tracks.isEmpty()) {
            return Failure::of(FailureKind::NotAvailable);
        }
        (void)m_account->replacePlaylist(playlistKey, tracks);
        return Result<void>::success();
    }
    const QList<qint64> ids = rowIds(tracks);
    if (playlistKey.isEmpty() || ids.isEmpty()) {
        return Failure::of(FailureKind::NotAvailable);
    }
    const std::optional<UserDataOperationGate::Lease> lease = m_gate.tryEnter();
    if (!lease) {
        return Failure::of(FailureKind::Cancelled, QStringLiteral("User data is being cleaned up"));
    }
    const Result<void> stored = m_collections.reorderPlaylistTracks(playlistKey, ids);
    if (stored) {
        emit playlistChanged(playlistKey);
    }
    return stored;
}

Result<qint64> TrackActions::persist(const Track& track)
{
    if (track.rowId > 0) {
        return track.rowId;
    }
    const QString key = catalogSourceKey(track);
    if (key.isEmpty()) {
        return Failure::of(FailureKind::InvalidResponse, QStringLiteral("The song has no identity"));
    }
    return track.isRemote() ? m_tracks.upsertRemoteTrack(track, key) : m_tracks.upsertLocalTrack(track, key);
}

bool TrackActions::isLiked(const Track& track)
{
    return likedLookup()(track);
}

QList<Track> TrackActions::withLikes(QList<Track> tracks)
{
    const std::function<bool(const Track&)> liked = likedLookup();
    for (Track& track : tracks) {
        track.liked = liked(track);
    }
    return tracks;
}

std::function<bool(const Track&)> TrackActions::likedLookup()
{
    std::optional<LikedIndex> account;
    if (m_account != nullptr && m_account->isActive()) {
        account = m_account->likedIndex();
    }
    std::function<bool(const Track&)> isSavedStation = [](const Track&) { return false; };
    if (m_savedStations != nullptr) {
        isSavedStation = m_savedStations->lookup();
    }
    return [this, account = std::move(account), isSavedStation = std::move(isSavedStation)](const Track& track) {
        if (addon::isStation(track)) {
            return isSavedStation(track);
        }
        if (account && account->hasTrack({track.remoteId, track.title, track.artist})) {
            return true;
        }
        const QString key = catalogSourceKey(track);
        return !key.isEmpty() && m_tracks.isLiked(key);
    };
}

std::optional<bool> TrackActions::toggleLike(const Track& track)
{
    if (addon::isStation(track)) {
        return m_savedStations == nullptr ? std::nullopt : m_savedStations->toggle(track);
    }
    // A copy of an account song (a downloaded file, a song another device
    // sent without its account id) is liked as that song.
    std::optional<Track> accountSong;
    if (m_account != nullptr && m_account->handles(track)) {
        accountSong = track;
    } else if (m_account != nullptr && m_account->isActive() && net::isHttpUrl(track.sourceUrl)) {
        accountSong = m_account->accountCopyOf(track);
        if (!accountSong) {
            return std::nullopt; // not this account's song: nothing to like it as
        }
    }
    if (!accountSong && !canKeep(track)) {
        return std::nullopt;
    }
    const std::optional<UserDataOperationGate::Lease> lease = m_gate.tryEnter();
    if (!lease) {
        return std::nullopt;
    }
    if (accountSong) {
        const bool likedBefore = isLiked(track);
        const std::optional<bool> liked = m_account->setLiked(*accountSong, !likedBefore);
        if (liked) {
            emit likedChanged(catalogSourceKey(*accountSong), *liked);
            if (*liked) {
                emit songLiked(*accountSong);
            }
        }
        return liked;
    }
    const QString key = catalogSourceKey(track);
    // The song needs its row before the flag can be set on it.
    if (!persist(track)) {
        return std::nullopt;
    }
    const bool liked = !m_tracks.isLiked(key);
    if (!m_tracks.setLiked(key, liked)) {
        return std::nullopt;
    }
    emit likedChanged(key, liked);
    if (liked) {
        emit songLiked(track);
    }
    return liked;
}

QList<Track> TrackActions::savedStations() const
{
    if (m_savedStations == nullptr) {
        return {};
    }
    QList<Track> stations = m_savedStations->stations();
    for (Track& station : stations) {
        if (!canPlay(station)) {
            station.unavailable = true;
            station.unavailableReason = tr("Its addon is off");
        }
    }
    return stations;
}

QList<Track> TrackActions::playlists()
{
    return ownPlaylists(m_groups.loadPlaylists(), accountPlaylistsActive());
}

bool TrackActions::accountPlaylistsActive() const
{
    return m_account != nullptr && m_account->isActive();
}

QList<Track> TrackActions::ownPlaylists(const QList<Track>& all, bool accountActive)
{
    // The account's playlists while its account is in use, then the ones
    // kept on this PC.
    QList<Track> mine;
    for (const Track& playlist : all) {
        if (playlist.origin != QLatin1StringView("account") || accountActive) {
            mine.append(playlist);
        }
    }
    return mine;
}

Result<void> TrackActions::addToPlaylist(const Track& track, const QString& playlistKey)
{
    if (!canKeep(track) || playlistKey.isEmpty()) {
        return Failure::of(FailureKind::NotAvailable);
    }
    if (account::AccountLibraryEditor::isAccountPlaylistKey(playlistKey)) {
        if (m_account == nullptr || !m_account->handles(track)) {
            return Failure::of(FailureKind::NotAvailable, QStringLiteral("only account songs go in account playlists"));
        }
        (void)m_account->addToPlaylist(playlistKey, track);
        return Result<void>::success();
    }
    const std::optional<UserDataOperationGate::Lease> lease = m_gate.tryEnter();
    if (!lease) {
        return Failure::of(FailureKind::Cancelled, QStringLiteral("User data is being cleaned up"));
    }
    const Result<qint64> row = persist(track);
    if (!row) {
        return row.failure();
    }
    const Result<void> added = m_collections.addTrackToPlaylist(playlistKey, row.value());
    if (added) {
        emit playlistChanged(playlistKey);
    }
    return added;
}

Result<QString> TrackActions::addToNewPlaylist(const Track& track, const QString& name)
{
    const QString title = name.trimmed();
    if (title.isEmpty() || !canKeep(track)) {
        return Failure::of(FailureKind::NotAvailable);
    }
    if (m_account != nullptr && m_account->handles(track)) {
        // Made on the service with the song in it; its key arrives later.
        (void)m_account->createPlaylist(title, {track});
        return QString();
    }
    qint64 createdId = 0;
    {
        const std::optional<UserDataOperationGate::Lease> lease = m_gate.tryEnter();
        if (!lease) {
            return Failure::of(FailureKind::Cancelled, QStringLiteral("User data is being cleaned up"));
        }
        const Result<qint64> created = m_collections.createPlaylist(title);
        if (!created) {
            return created.failure();
        }
        createdId = created.value();
    }
    QString key;
    for (const Track& playlist : playlists()) {
        if (playlist.rowId == createdId) {
            key = playlist.sourceUrl;
            break;
        }
    }
    emit playlistsChanged();
    if (key.isEmpty()) {
        return Failure::of(FailureKind::Storage, QStringLiteral("The new playlist was not found"));
    }
    const Result<void> added = addToPlaylist(track, key);
    if (!added) {
        return added.failure();
    }
    return key;
}

Result<void> TrackActions::removeFromPlaylist(const Track& track, const QString& playlistKey)
{
    if (account::AccountLibraryEditor::isAccountPlaylistKey(playlistKey)) {
        return removeAllFromPlaylist({track}, playlistKey);
    }
    if (playlistKey.isEmpty() || track.rowId <= 0) {
        return Failure::of(FailureKind::NotAvailable);
    }
    const std::optional<UserDataOperationGate::Lease> lease = m_gate.tryEnter();
    if (!lease) {
        return Failure::of(FailureKind::Cancelled, QStringLiteral("User data is being cleaned up"));
    }
    const Result<void> removed = m_collections.removeTrackFromPlaylist(playlistKey, track.rowId);
    if (removed) {
        emit playlistChanged(playlistKey);
    }
    return removed;
}

void TrackActions::openAlbum(const Track& track)
{
    emit albumRequested(track);
}

void TrackActions::openArtist(const Track& track)
{
    emit artistRequested(track);
}

} // namespace lmp::core
