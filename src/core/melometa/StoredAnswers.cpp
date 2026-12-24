#include "core/melometa/StoredAnswers.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QPromise>
#include <QSaveFile>
#include <QtConcurrent/QtConcurrentRun>

#include <utility>

namespace lmp::core::melometa {

namespace {

constexpr int kHttpOk = 200;

} // namespace

struct StoredAnswers::Pending {
    net::HttpRequest request;
    QPromise<Outcome> promise;
    // Tells when the caller cancels.
    QFutureWatcher<Outcome>* caller = nullptr;
    QFuture<Outcome> asked;
    std::optional<Stored> stored;
};

StoredAnswers::StoredAnswers(net::IHttpTransport& transport, QString folder, qint64 budgetBytes, QObject* parent)
    : QObject(parent)
    , m_transport(transport)
    , m_folder(std::move(folder))
    , m_budget(budgetBytes)
    // As if the budget were used up: the first write of a run looks.
    , m_writtenSinceTrim(budgetBytes)
{
    m_worker.setMaxThreadCount(1);
}

StoredAnswers::~StoredAnswers()
{
    m_worker.waitForDone();
    while (!m_pending.empty()) {
        const RequestId id = m_pending.begin()->first;
        m_pending.begin()->second->asked.cancel();
        finish(id, Failure::of(FailureKind::Cancelled));
    }
}

QFuture<Result<net::HttpResponse>> StoredAnswers::send(const net::HttpRequest& request)
{
    const RequestId id = ++m_lastId;
    auto pending = std::make_unique<Pending>();
    pending->request = request;
    pending->promise.start();
    const QFuture<Outcome> future = pending->promise.future();
    pending->caller = new QFutureWatcher<Outcome>(this);
    connect(pending->caller, &QFutureWatcherBase::canceled, this, [this, id]() { onCancelled(id); });
    pending->caller->setFuture(future);
    m_pending.emplace(id, std::move(pending));

    QtConcurrent::run(&m_worker, &StoredAnswers::read, pathFor(request))
        .then(this, [this, id](const std::optional<Stored>& stored) { onStored(id, stored); });
    return future;
}

void StoredAnswers::onStored(RequestId id, const std::optional<Stored>& stored)
{
    const auto entry = m_pending.find(id);
    if (entry == m_pending.end()) {
        return;
    }
    if (stored && stored->fresh) {
        finish(id, net::HttpResponse{kHttpOk, {}, stored->body});
        return;
    }
    Pending& pending = *entry->second;
    pending.stored = stored;
    pending.asked = m_transport.send(pending.request);
    // A copy: an answer that is there already may end `pending` at once.
    QFuture<Outcome> asked = pending.asked;
    asked.then(this, [this, id](const Outcome& outcome) { onAnswer(id, outcome); });
}

void StoredAnswers::onAnswer(RequestId id, const Outcome& outcome)
{
    const auto entry = m_pending.find(id);
    if (entry == m_pending.end()) {
        return;
    }
    if (outcome) {
        m_worker.start([this, path = pathFor(entry->second->request), body = outcome.value().body]() { write(path, body); });
        finish(id, outcome);
        return;
    }
    const std::optional<Stored> stored = entry->second->stored;
    // An older answer is better than none, except to "there is no such thing".
    if (stored && outcome.failure().kind != FailureKind::NotFound) {
        finish(id, net::HttpResponse{kHttpOk, {}, stored->body});
        return;
    }
    finish(id, outcome);
}

void StoredAnswers::onCancelled(RequestId id)
{
    const auto entry = m_pending.find(id);
    if (entry != m_pending.end()) {
        entry->second->asked.cancel();
        finish(id, Failure::of(FailureKind::Cancelled));
    }
}

void StoredAnswers::finish(RequestId id, Outcome outcome)
{
    auto entry = m_pending.extract(id);
    if (entry.empty()) {
        return;
    }
    const std::unique_ptr<Pending> pending = std::move(entry.mapped());
    pending->caller->disconnect(this);
    // Not deleted here: this may run inside one of its signals.
    pending->caller->deleteLater();
    [[maybe_unused]] const bool added = pending->promise.addResult(std::move(outcome));
    pending->promise.finish();
}

QString StoredAnswers::pathFor(const net::HttpRequest& request) const
{
    const QByteArray address = request.url.toEncoded();
    const QByteArray name = QCryptographicHash::hash(address, QCryptographicHash::Sha256).toHex();
    return m_folder + QLatin1Char('/') + QString::fromLatin1(name);
}

std::optional<StoredAnswers::Stored> StoredAnswers::read(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QDateTime fetched = QFileInfo(file).lastModified();
    // A date to come (the clock was wrong then, or is now) says nothing.
    const bool fresh = fetched <= now && fetched.addDuration(Fresh) > now;
    return Stored{.body = file.readAll(), .fresh = fresh};
}

void StoredAnswers::write(const QString& path, const QByteArray& body)
{
    QSaveFile file(path);
    // A copy that cannot be kept is only asked for again.
    if (!QDir().mkpath(m_folder) || !file.open(QIODevice::WriteOnly) || file.write(body) != body.size()
        || !file.commit()) {
        return;
    }
    constexpr qint64 trimSteps = 8;
    m_writtenSinceTrim += body.size();
    if (m_writtenSinceTrim >= m_budget / trimSteps) {
        trim();
        m_writtenSinceTrim = 0;
    }
}

void StoredAnswers::trim()
{
    const QFileInfoList newestFirst = QDir(m_folder).entryInfoList(QDir::Files, QDir::Time);
    qint64 kept = 0;
    for (const QFileInfo& file : newestFirst) {
        kept += file.size();
        if (kept > m_budget) {
            // One that cannot be removed now goes the next time.
            [[maybe_unused]] const bool removed = QFile::remove(file.filePath());
        }
    }
}

} // namespace lmp::core::melometa
