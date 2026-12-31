#include "core/melometa/ListsDownload.h"

#include "core/library/UserDataOperationGate.h"
#include "core/melometa/DailyLists.h"
#include "core/melometa/HomeCountry.h"
#include "core/net/IHttpTransport.h"
#include "core/playback/PlaybackClock.h"

#include <QLoggingCategory>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <optional>
#include <utility>

namespace lmp::core::melometa {

namespace {

Q_LOGGING_CATEGORY(melometaLog, "lmp.melometa")

constexpr std::chrono::seconds kIndexTimeout{20};
constexpr std::chrono::seconds kSmallFileTimeout{60};
// 11 MB on a slow connection.
constexpr std::chrono::minutes kSongListTimeout{10};

// Held while files are read or written, so that "Delete all data" waits for
// it. Null while data is being deleted.
[[nodiscard]] std::shared_ptr<UserDataOperationGate::Lease> enter(UserDataOperationGate& gate)
{
    std::optional<UserDataOperationGate::Lease> lease = gate.tryEnter();
    return lease ? std::make_shared<UserDataOperationGate::Lease>(std::move(*lease)) : nullptr;
}

[[nodiscard]] Failure dataIsBeingDeleted()
{
    return Failure::of(FailureKind::NotAvailable, QStringLiteral("data is being deleted"));
}

} // namespace

ListsDownload::ListsDownload(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
    , m_files(m_deps.paths)
    , m_nextIndex(m_deps.clock.createTimer([this]() { update(); }))
{
    m_worker.setMaxThreadCount(1);
}

ListsDownload::~ListsDownload()
{
    stop();
    m_worker.waitForDone();
}

void ListsDownload::update()
{
    if (m_deps.address.isEmpty() || !m_deps.allowed()) {
        stop();
        return;
    }
    m_inUse = true;
    if (m_deps.metered()) {
        cancelSongList();
    }
    if (m_deps.online() && !m_asking && !m_nextIndex->isActive()) {
        checkInstalled();
    }
    fetchMissing();
    finishWaiting();
}

QFuture<void> ListsDownload::fetchCountry(const QString& code)
{
    if (!isCountryCode(code)) {
        return QtFuture::makeReadyVoidFuture();
    }
    m_opened.insert(code);
    Waiting waiting{.path = countryPath(code), .promise = {}};
    waiting.promise.start();
    QFuture<void> brought = waiting.promise.future();
    m_waiting.push_back(std::move(waiting));
    update();
    return brought;
}

bool ListsDownload::removeAll()
{
    stop();
    m_worker.waitForDone();
    return m_files.removeAll();
}

void ListsDownload::stop()
{
    ++m_run;
    m_nextIndex->stop();
    m_indexAnswer.cancel();
    for (QFuture<Answer>& answer : m_active) {
        answer.cancel();
    }
    m_active.clear();
    m_failed.clear();
    m_opened.clear();
    m_failures = 0;
    m_inUse = false;
    m_asking = false;
    m_hasIndex = false;
    m_homeListsNew = false;
    finishWaiting();
    followHomeLists();
}

void ListsDownload::checkInstalled()
{
    const std::shared_ptr<UserDataOperationGate::Lease> reading = enter(m_deps.gate);
    if (!reading) {
        retryLater();
        return;
    }
    m_asking = true;
    followHomeLists();
    whenDone(QtConcurrent::run(&m_worker, [this, reading]() { return m_files.check(); }),
             [this](const QHash<QString, QByteArray>& checksums) {
                 m_installed = checksums;
                 askForIndex();
             });
}

void ListsDownload::askForIndex()
{
    m_indexAnswer = send(QStringLiteral("index.json"), ListsIndex::MaxBytes, kIndexTimeout);
    whenDone(m_indexAnswer, [this](const Answer& answer) { onIndex(answer); });
}

void ListsDownload::onIndex(const Answer& answer)
{
    m_asking = false;
    const Result<ListsIndex> index = answer ? parseListsIndex(answer.value().body) : answer.failure();
    if (!index) {
        qCWarning(melometaLog) << "The lists index could not be used:" << index.failure().detail;
        retryLater();
        finishWaiting();
        followHomeLists();
        return;
    }

    m_index = index.value();
    m_hasIndex = true;
    m_failed.clear();
    m_nextIndex->start(RenewAfter);
    fetchMissing();
    forgetFailuresWhenDone();
    finishWaiting();
    followHomeLists();
}

void ListsDownload::fetchMissing()
{
    if (!m_hasIndex || !m_deps.online()) {
        return;
    }
    for (const Wanted& wanted : wantedFiles()) {
        const bool here = m_installed.value(wanted.path) == wanted.file.sha256;
        // The song list comes last: checking it would keep Home waiting.
        const bool mustWait = wanted.path == m_deps.paths.songList && !m_active.isEmpty();
        if (!here && !mustWait && !m_active.contains(wanted.path) && !m_failed.contains(wanted.path)) {
            fetch(wanted);
        }
    }
}

QList<ListsDownload::Wanted> ListsDownload::wantedFiles() const
{
    QList<Wanted> wanted{{.path = m_deps.paths.dailyLists, .file = m_index.daily}};
    QSet<QString> countries = m_opened;
    countries.insert(m_deps.homeCountry());
    for (const QString& code : std::as_const(countries)) {
        if (const auto file = m_index.countries.constFind(code); file != m_index.countries.cend()) {
            wanted.append({.path = countryPath(code), .file = *file});
        }
    }
    if (!m_deps.metered()) {
        wanted.append({.path = m_deps.paths.songList, .file = m_index.songs});
    }
    return wanted;
}

void ListsDownload::fetch(const Wanted& wanted)
{
    const bool isSongList = wanted.path == m_deps.paths.songList;
    const QFuture<Answer> answer = send(wanted.file.path, wanted.file.bytes,
                                        isSongList ? std::chrono::milliseconds(kSongListTimeout) : kSmallFileTimeout);
    m_active.insert(wanted.path, answer);
    whenDone(answer, [this, wanted](const Answer& file) { onFile(wanted, file); });
}

void ListsDownload::onFile(const Wanted& wanted, const Answer& answer)
{
    if (!answer) {
        onFileFailed(wanted, answer.failure());
        return;
    }
    const std::shared_ptr<UserDataOperationGate::Lease> writing = enter(m_deps.gate);
    if (!writing) {
        onFileFailed(wanted, dataIsBeingDeleted());
        return;
    }
    whenDone(QtConcurrent::run(&m_worker,
                               [this, writing, wanted, content = answer.value().body]() {
                                   return m_files.install(wanted.path, wanted.file, content);
                               }),
             [this, wanted](const Result<void>& installed) { onInstalled(wanted, installed); });
}

void ListsDownload::onInstalled(const Wanted& wanted, const Result<void>& installed)
{
    if (!installed) {
        onFileFailed(wanted, installed.failure());
        return;
    }
    m_active.remove(wanted.path);
    m_installed.insert(wanted.path, wanted.file.sha256);
    // Noted before the next file is asked for, which may be done at once and
    // would then tell of it as well.
    m_homeListsNew = m_homeListsNew || isHomeList(wanted.path);
    // The index may have become another while this one was on its way.
    fetchMissing();
    forgetFailuresWhenDone();
    announce(wanted.path);
    finishWaiting();
    followHomeLists();
}

void ListsDownload::onFileFailed(const Wanted& wanted, const Failure& failure)
{
    qCWarning(melometaLog) << "The list" << wanted.file.path << "was not installed:" << failure.detail;
    m_active.remove(wanted.path);
    // One wait for all the files of an index.
    if (m_failed.isEmpty()) {
        retryLater();
    }
    m_failed.insert(wanted.path);
    fetchMissing();
    announceHomeLists();
    finishWaiting();
    followHomeLists();
}

void ListsDownload::cancelSongList()
{
    const auto songList = m_active.find(m_deps.paths.songList);
    // Once it is all here, it may as well be installed.
    if (songList == m_active.end() || songList->isFinished()) {
        return;
    }
    QFuture<Answer> answer = *songList;
    m_active.erase(songList);
    answer.cancel();
}

void ListsDownload::retryLater()
{
    std::chrono::milliseconds wait = FirstRetryAfter;
    for (int failure = 0; failure < m_failures && wait < LongestRetryAfter; ++failure) {
        wait *= RetryGrowth;
    }
    ++m_failures;
    m_nextIndex->start(std::min(wait, LongestRetryAfter));
}

void ListsDownload::forgetFailuresWhenDone()
{
    if (m_active.isEmpty() && m_failed.isEmpty()) {
        m_failures = 0;
    }
}

void ListsDownload::announce(const QString& path)
{
    if (path == m_deps.paths.songList) {
        emit songListChanged();
        return;
    }
    if (!isHomeList(path)) {
        emit countryListsChanged();
        return;
    }
    announceHomeLists();
}

void ListsDownload::announceHomeLists()
{
    // Together, so that Home changes once.
    if (m_homeListsNew && !isHomeListUnderway()) {
        m_homeListsNew = false;
        emit homeListsChanged();
    }
}

bool ListsDownload::isBringingHomeLists() const
{
    return m_asking || isHomeListUnderway();
}

void ListsDownload::followHomeLists()
{
    if (isBringingHomeLists() != m_toldOfHomeLists) {
        m_toldOfHomeLists = !m_toldOfHomeLists;
        emit bringingHomeListsChanged();
    }
}

bool ListsDownload::isHomeListUnderway() const
{
    return std::any_of(m_active.keyBegin(), m_active.keyEnd(),
                       [this](const QString& path) { return isHomeList(path); });
}

void ListsDownload::finishWaiting()
{
    const auto firstDone = std::stable_partition(m_waiting.begin(), m_waiting.end(), [this](const Waiting& waiting) {
        return m_asking || m_active.contains(waiting.path);
    });
    // Taken out first: whoever waited may ask for the next country at once.
    std::vector<Waiting> done(std::make_move_iterator(firstDone), std::make_move_iterator(m_waiting.end()));
    m_waiting.erase(firstDone, m_waiting.end());
    for (Waiting& waiting : done) {
        waiting.promise.finish();
    }
}

QString ListsDownload::countryPath(const QString& code) const
{
    return countryListsPath(m_deps.paths.dailyLists, code);
}

bool ListsDownload::isHomeList(const QString& path) const
{
    return path == m_deps.paths.dailyLists || path == countryPath(m_deps.homeCountry());
}

QFuture<ListsDownload::Answer> ListsDownload::send(const QString& path, qint64 maxBytes,
                                                   std::chrono::milliseconds timeout)
{
    net::HttpRequest request;
    request.url = m_deps.address.resolved(QUrl(path));
    request.headers = {{QByteArrayLiteral("User-Agent"), m_deps.userAgent}};
    request.timeout = timeout;
    // The files are where the index is, never at another host.
    request.redirects = net::RedirectPolicy::Refuse;
    request.maxResponseBytes = maxBytes;
    return m_deps.transport.send(request);
}

template <typename Value, typename Then>
void ListsDownload::whenDone(QFuture<Value> future, Then then)
{
    future.then(this, [this, run = m_run, then = std::move(then)](const Value& value) {
        if (run == m_run) {
            then(value);
        }
    });
}

} // namespace lmp::core::melometa
