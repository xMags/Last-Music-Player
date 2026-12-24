#include "core/library/MissingDetailsFinder.h"

#include "core/db/FoundDetailsRepository.h"
#include "core/library/ArtworkCache.h"
#include "core/library/UserDataOperationGate.h"

#include <QDateTime>
#include <QtConcurrent/QtConcurrentRun>

#include <memory>
#include <optional>
#include <utility>

namespace lmp::core {

namespace {

// Nothing was found, as opposed to nobody answering: asking again soon would
// give the same.
[[nodiscard]] bool isFinal(const Failure& failure)
{
    switch (failure.kind) {
    case FailureKind::NotFound:
    case FailureKind::Forbidden:
    case FailureKind::InvalidResponse:
        return true;
    default:
        return false;
    }
}

} // namespace

MissingDetailsFinder::MissingDetailsFinder(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
    m_worker.setMaxThreadCount(1);
    m_retry.setSingleShot(true);
    m_retry.setInterval(RetryAfter);
    connect(&m_retry, &QTimer::timeout, this, &MissingDetailsFinder::update);
    m_announce.setSingleShot(true);
    m_announce.setInterval(ChangeInterval);
    connect(&m_announce, &QTimer::timeout, this, &MissingDetailsFinder::changed);
}

MissingDetailsFinder::~MissingDetailsFinder()
{
    m_worker.waitForDone();
}

void MissingDetailsFinder::update()
{
    if (!m_deps.allowed()) {
        stop();
        return;
    }
    if (m_running) {
        m_readAgain = true;
        return;
    }
    start();
}

void MissingDetailsFinder::start()
{
    m_retry.stop();
    m_failures = 0;
    m_readAgain = false;
    m_waiting = m_deps.details.incomplete(QDateTime::currentDateTimeUtc().addDuration(-AskAgainAfter));
    m_running = !m_waiting.isEmpty();
    if (m_running) {
        lookUpNext();
    }
}

void MissingDetailsFinder::stop()
{
    ++m_run;
    m_retry.stop();
    m_waiting.clear();
    m_running = false;
}

void MissingDetailsFinder::lookUpNext()
{
    if (m_waiting.isEmpty()) {
        m_running = false;
        if (m_readAgain) {
            update();
        }
        return;
    }
    const AlbumLookup lookup = m_waiting.takeFirst();
    whenDone(m_deps.findAlbum(lookup),
             [this, lookup](const Result<FoundAlbum>& album) { onAlbum(lookup, album); });
}

void MissingDetailsFinder::onAlbum(const AlbumLookup& lookup, const Result<FoundAlbum>& album)
{
    if (!album && !isFinal(album.failure())) {
        onFailure();
        return;
    }
    if (!album) {
        save(lookup, {}, {});
        return;
    }
    if (album.value().coverUrl.isEmpty()) {
        save(lookup, album.value().title, {});
        return;
    }
    whenDone(m_deps.fetchPicture(album.value().coverUrl),
             [this, lookup, found = album.value()](const Result<QByteArray>& picture) {
                 onPicture(lookup, found, picture);
             });
}

void MissingDetailsFinder::onPicture(const AlbumLookup& lookup, const FoundAlbum& album,
                                     const Result<QByteArray>& picture)
{
    if (!picture && !isFinal(picture.failure())) {
        onFailure();
        return;
    }
    if (!picture) {
        save(lookup, album.title, {});
        return;
    }

    std::optional<UserDataOperationGate::Lease> lease = m_deps.gate.tryEnter();
    if (!lease) {
        stop();
        return;
    }
    // Held until the picture is written, so that a clean-up of the covers
    // folder waits for it.
    const auto writing = std::make_shared<UserDataOperationGate::Lease>(std::move(*lease));
    const ArtworkCache& covers = m_deps.covers;
    whenDone(QtConcurrent::run(&m_worker,
                               [&covers, writing, address = album.coverUrl, bytes = picture.value()]() {
                                   return covers.keepFound(address, bytes);
                               }),
             [this, lookup, title = album.title](const QString& coverAddress) {
                 save(lookup, title, coverAddress);
             });
}

void MissingDetailsFinder::save(const AlbumLookup& lookup, const QString& albumTitle, const QString& coverAddress)
{
    const std::optional<UserDataOperationGate::Lease> lease = m_deps.gate.tryEnter();
    if (!lease) {
        stop();
        return;
    }
    if (!m_deps.details.save(lookup, albumTitle, coverAddress, QDateTime::currentDateTimeUtc())) {
        onFailure();
        return;
    }
    m_failures = 0;
    const bool foundAlbumName = lookup.album.isEmpty() && !albumTitle.isEmpty();
    const bool foundSomething = !coverAddress.isEmpty() || foundAlbumName;
    if (foundAlbumName && coverAddress.isEmpty()) {
        // The cover can be looked for by that name now.
        m_readAgain = true;
    }
    if (foundSomething && !m_announce.isActive()) {
        m_announce.start();
    }
    continueSoon();
}

void MissingDetailsFinder::onFailure()
{
    ++m_failures;
    if (m_failures < MaxFailures) {
        continueSoon();
        return;
    }
    stop();
    m_retry.start();
}

void MissingDetailsFinder::continueSoon()
{
    // From the event loop: many answers at once would otherwise nest.
    QTimer::singleShot(0, this, [this, run = m_run]() {
        if (run == m_run) {
            lookUpNext();
        }
    });
}

template <typename Value, typename Then>
void MissingDetailsFinder::whenDone(QFuture<Value> future, Then then)
{
    future.then(this, [this, run = m_run, then = std::move(then)](const Value& value) {
        if (run == m_run) {
            then(value);
        }
    });
}

} // namespace lmp::core
