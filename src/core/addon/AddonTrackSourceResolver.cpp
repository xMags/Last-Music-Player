#include "core/addon/AddonTrackSourceResolver.h"

#include "core/addon/AddonList.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/addon/AddonSongMatch.h"
#include "core/db/TrackRepository.h"
#include "core/mode/ModeService.h"
#include "core/model/CatalogSourceKey.h"
#include "core/playback/PlayerController.h"

#include <QPromise>
#include <QStringList>

#include <algorithm>
#include <utility>

namespace lmp::core::addon {

namespace {

// Songs remembered at most; a forgotten one is only searched for again.
constexpr qsizetype kMaxRemembered = 1000;

} // namespace

// One song being looked for, passed along from answer to answer.
struct AddonTrackSourceResolver::Search {
    Track track;
    QString key;
    Purpose purpose = Purpose::Play;
    mode::RemoteScope scope;
    // Addons not asked yet, and the one being tried with its songs.
    QList<AddonConnection> waiting;
    AddonConnection addon;
    QStringList songIds;
    // The song being tried is the one its own addon offered.
    bool triesOwnSong = false;
    Failure failure = Failure::of(FailureKind::NotFound, QStringLiteral("no addon has the song"));
    QPromise<Result<TrackSource>> answer;
};

AddonTrackSourceResolver::AddonTrackSourceResolver(Dependencies dependencies)
    : m_deps(dependencies)
{
}

AddonTrackSourceResolver::~AddonTrackSourceResolver() = default;

QFuture<Result<TrackSource>> AddonTrackSourceResolver::resolve(const Track& track)
{
    return startSearch(track, Purpose::Play);
}

QFuture<Result<TrackSource>> AddonTrackSourceResolver::refresh(const Track& track)
{
    m_found.remove(catalogSourceKey(track));
    return startSearch(track, Purpose::Play);
}

QFuture<Result<QUrl>> AddonTrackSourceResolver::downloadUrl(const Track& track)
{
    return startSearch(track, Purpose::Download).then([](const Result<TrackSource>& found) -> Result<QUrl> {
        if (!found) {
            return found.failure();
        }
        return found.value().url;
    });
}

std::optional<AddonSongIdentity> AddonTrackSourceResolver::playedAs(const Track& track) const
{
    const auto found = m_found.constFind(catalogSourceKey(track));
    if (found != m_found.constEnd()) {
        return AddonSongIdentity{.addonId = found->addonId, .songId = found->songId};
    }
    return addonSongIdentity(track);
}

void AddonTrackSourceResolver::prepare(const Track& track)
{
    const QString key = catalogSourceKey(track);
    if (key.isEmpty() || m_prepared.contains(key)) {
        return;
    }
    if (m_prepared.size() >= kMaxRemembered) {
        m_prepared.clear();
    }
    m_prepared.insert(key);
    startSearch(track, Purpose::Prepare).then(&m_context, [this, key](const Result<TrackSource>& prepared) {
        if (!prepared) {
            m_prepared.remove(key);
        }
    });
}

QFuture<Result<TrackSource>> AddonTrackSourceResolver::startSearch(const Track& track, Purpose purpose)
{
    const auto search = std::make_shared<Search>();
    search->track = track;
    search->key = catalogSourceKey(track);
    search->purpose = purpose;
    search->scope = m_deps.mode.captureScope();
    const AddonAbility needed = purpose == Purpose::Download ? AddonAbility::Download : AddonAbility::Stream;
    search->waiting = m_deps.addons.connections(needed | AddonAbility::Match);
    search->answer.start();
    if (search->waiting.isEmpty()) {
        search->failure = Failure::of(FailureKind::NotAvailable, QStringLiteral("no playback addon"));
    }
    startWithKnownSong(*search, m_deps.addons.connections(needed));
    if (isEpisode(track) || isStation(track)) {
        // Others can only find songs, and one of the same name is not it.
        search->waiting.clear();
        search->failure = Failure::of(FailureKind::NotFound, QStringLiteral("its addon is not in use"));
    }
    tryNextSong(search);
    return search->answer.future();
}

void AddonTrackSourceResolver::startWithKnownSong(Search& search, const QList<AddonConnection>& addons) const
{
    const auto startWith = [&search, &addons](const QString& addonId, const QString& songId) {
        const auto addon =
            std::find_if(addons.cbegin(), addons.cend(),
                         [&addonId](const AddonConnection& connection) { return connection.addonId == addonId; });
        if (addon == addons.cend()) {
            return false;
        }
        search.addon = *addon;
        search.songIds = {songId};
        return true;
    };
    const std::optional<AddonSongIdentity> own = addonSongIdentity(search.track);
    search.triesOwnSong = own && startWith(own->addonId, own->songId);
    const auto found = m_found.constFind(search.key);
    if (!search.triesOwnSong && found != m_found.constEnd()) {
        startWith(found->addonId, found->songId);
    }
}

void AddonTrackSourceResolver::askNextAddon(const std::shared_ptr<Search>& search)
{
    if (search->waiting.isEmpty()) {
        search->answer.addResult(search->failure);
        search->answer.finish();
        return;
    }
    search->addon = search->waiting.takeFirst();
    m_deps.client.findSongs(search->addon, search->track)
        .then(&m_context, [this, search](const Result<QList<AddonSong>>& songs) {
            if (!songs) {
                search->failure = songs.failure();
                askNextAddon(search);
                return;
            }
            for (const AddonSong& song : matchingSongs(search->track, songs.value()).mid(0, MaxSongsPerAddon)) {
                search->songIds.append(song.id);
            }
            tryNextSong(search);
        });
}

void AddonTrackSourceResolver::tryNextSong(const std::shared_ptr<Search>& search)
{
    if (!m_deps.mode.isCurrent(search->scope)) {
        search->answer.addResult(Failure::of(FailureKind::Cancelled, QStringLiteral("the music source changed")));
        search->answer.finish();
        return;
    }
    if (search->songIds.isEmpty()) {
        askNextAddon(search);
        return;
    }
    const QString songId = search->songIds.takeFirst();
    const AddonAbilities abilities = m_deps.addons.abilitiesOf(search->addon.addonId);
    if (search->purpose == Purpose::Prepare && !abilities.testFlag(AddonAbility::Prepare)) {
        // Knowing which song it is already saves the search.
        finish(*search, songId);
        return;
    }
    QFuture<Result<void>> tried = search->purpose == Purpose::Prepare
        ? m_deps.client.prepare(search->addon, songId)
        : m_deps.client.checkStream(search->addon, songId);
    tried.then(&m_context, [this, search, songId](const Result<void>& works) {
        if (works) {
            finish(*search, songId);
            return;
        }
        search->failure = works.failure();
        // An addon that does not answer is not waited for a second time; one
        // that lost just this id may still have the song.
        if (search->triesOwnSong && works.failure().kind != FailureKind::NotFound) {
            search->waiting.removeIf([&search](const AddonConnection& connection) {
                return connection.addonId == search->addon.addonId;
            });
        }
        search->triesOwnSong = false;
        tryNextSong(search);
    });
}

void AddonTrackSourceResolver::finish(Search& search, const QString& songId)
{
    if (m_found.size() >= kMaxRemembered) {
        m_found.clear();
    }
    if (!search.key.isEmpty()) {
        m_found.insert(search.key, {search.addon.addonId, songId});
    }
    if (search.purpose == Purpose::Play && !search.key.isEmpty()) {
        // Without its row the song still plays, only uncounted.
        [[maybe_unused]] const Result<qint64> kept = m_deps.tracks.upsertRemoteTrack(search.track, search.key);
    }
    search.answer.addResult(TrackSource(search.purpose == Purpose::Download
                                            ? AddonClient::downloadUrl(search.addon, songId)
                                            : AddonClient::streamUrl(search.addon, songId)));
    search.answer.finish();
}

AddonSongPreparer::AddonSongPreparer(PlayerController& player, const mode::ModeService& mode,
                                     AddonTrackSourceResolver& resolver, QObject* parent)
    : QObject(parent)
    , m_player(player)
    , m_mode(mode)
    , m_resolver(resolver)
{
    // Once the song plays, so its own search is not slowed down.
    connect(&m_player, &PlayerController::stateChanged, this, &AddonSongPreparer::onStateChanged);
    connect(&m_player, &PlayerController::queueChanged, this, &AddonSongPreparer::prepareUpcoming);
}

void AddonSongPreparer::onStateChanged()
{
    if (m_player.state() == PlayerController::State::Playing) {
        m_resolver.forgetPrepared();
        prepareUpcoming();
    }
}

void AddonSongPreparer::prepareUpcoming()
{
    if (!m_mode.capabilities().prepareUpcomingSongs || m_player.state() != PlayerController::State::Playing) {
        return;
    }
    const QList<QueueEntry> upcoming = m_player.visibleQueue();
    for (qsizetype index = 0; index < upcoming.size() && index < Lookahead; ++index) {
        const Track& track = upcoming.at(index).track;
        if (track.isRemote() && !track.offline) {
            m_resolver.prepare(track);
        }
    }
}

} // namespace lmp::core::addon
