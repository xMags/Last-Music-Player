#include "core/melometa/PacedTransport.h"

#include "core/playback/PlaybackClock.h"

#include <QFutureWatcher>
#include <QPromise>
#include <QString>

#include <algorithm>
#include <utility>

namespace lmp::core::melometa {

namespace {

constexpr int kTooManyRequests = 429;
constexpr int kServiceUnavailable = 503;

[[nodiscard]] bool isRefusal(const Failure& failure)
{
    return failure.httpStatus == kTooManyRequests || failure.httpStatus == kServiceUnavailable;
}

} // namespace

struct PacedTransport::Pending {
    net::HttpRequest request;
    QPromise<Outcome> promise;
    // Reports that the caller cancelled the future it was given. A child of
    // the transport, deleted later: finishing can happen inside its signal.
    QFutureWatcher<Outcome>* watcher = nullptr;
    // The sent request; invalid while queued.
    QFuture<Outcome> sent;
    int attempts = 0;
};

PacedTransport::PacedTransport(const Dependencies& dependencies, QObject* parent)
    : QObject(parent)
    , m_transport(dependencies.transport)
    , m_clock(dependencies.clock)
    , m_userAgent(dependencies.userAgent)
    , m_interval(dependencies.interval)
    , m_timer(dependencies.clock.createTimer([this]() { startNext(); }))
{
}

PacedTransport::~PacedTransport()
{
    m_timer->stop();
    m_queue.clear();
    while (!m_pending.empty()) {
        const auto& [id, pending] = *m_pending.begin();
        pending->sent.cancel();
        finish(id, Failure::of(FailureKind::Cancelled, QStringLiteral("service queue closed")));
    }
}

QFuture<Result<net::HttpResponse>> PacedTransport::send(const net::HttpRequest& request)
{
    if (pauseLeft() > LongestWait) {
        return QtFuture::makeReadyValueFuture(Outcome(pausedFailure()));
    }

    const RequestId id = ++m_lastId;
    auto pending = std::make_unique<Pending>();
    pending->request = request;
    if (pending->request.header("User-Agent").isEmpty()) {
        pending->request.headers.append({QByteArrayLiteral("User-Agent"), m_userAgent});
    }
    pending->promise.start();
    QFuture<Outcome> future = pending->promise.future();
    pending->watcher = new QFutureWatcher<Outcome>(this);
    connect(pending->watcher, &QFutureWatcherBase::canceled, this, [this, id]() { onCancelled(id); });
    pending->watcher->setFuture(future);

    m_pending.emplace(id, std::move(pending));
    m_queue.push_back(id);
    startNext();
    return future;
}

void PacedTransport::startNext()
{
    while (!m_queue.empty() && m_pending.size() - m_queue.size() < MaxInFlight) {
        const std::uint64_t now = m_clock.nowMilliseconds();
        const std::uint64_t earliest = std::max(m_nextStart, m_pausedUntil);
        if (now < earliest) {
            m_timer->start(std::chrono::milliseconds(earliest - now));
            return;
        }
        const RequestId id = m_queue.front();
        m_queue.pop_front();
        m_nextStart = now + static_cast<std::uint64_t>(m_interval.count());
        start(id);
    }
}

void PacedTransport::start(RequestId id)
{
    Pending& pending = *m_pending.at(id);
    ++pending.attempts;
    // Kept here too: an answer that is already there finishes the request,
    // and with it `pending`, before then() returns.
    QFuture<Outcome> sent = m_transport.send(pending.request);
    pending.sent = sent;
    sent.then(this, [this, id](const Outcome& outcome) { onAnswer(id, outcome); });
}

void PacedTransport::onAnswer(RequestId id, const Outcome& outcome)
{
    const auto found = m_pending.find(id);
    if (found == m_pending.end()) {
        return;
    }

    if (outcome || !isRefusal(outcome.failure())) {
        m_refusals = 0;
        finish(id, outcome);
        startNext();
        return;
    }

    pauseAfter(outcome.failure());
    if (pauseLeft() > LongestWait) {
        finish(id, outcome);
        failQueued();
        return;
    }
    if (found->second->attempts >= MaxAttempts) {
        finish(id, outcome);
    } else {
        found->second->sent = {};
        m_queue.push_front(id);
    }
    startNext();
}

void PacedTransport::onCancelled(RequestId id)
{
    const auto found = m_pending.find(id);
    if (found == m_pending.end()) {
        return;
    }
    std::erase(m_queue, id);
    found->second->sent.cancel();
    finish(id, Failure::of(FailureKind::Cancelled, QStringLiteral("request cancelled")));
    startNext();
}

void PacedTransport::pauseAfter(const Failure& refusal)
{
    std::chrono::milliseconds pause = FirstBackOff;
    for (int doubled = 0; doubled < m_refusals && pause < LongestBackOff; ++doubled) {
        pause *= 2;
    }
    pause = std::min(pause, LongestBackOff);
    ++m_refusals;

    if (refusal.retryAfterSeconds) {
        // At least the usual gap: some services answer "0".
        pause = std::max<std::chrono::milliseconds>(std::chrono::seconds(*refusal.retryAfterSeconds), m_interval);
    }
    const std::uint64_t until = m_clock.nowMilliseconds() + static_cast<std::uint64_t>(pause.count());
    m_pausedUntil = std::max(m_pausedUntil, until);
}

void PacedTransport::failQueued()
{
    // Taken first: finishing a future can bring a new request in.
    const std::deque<RequestId> queued = std::exchange(m_queue, {});
    for (const RequestId id : queued) {
        if (m_pending.contains(id)) {
            finish(id, pausedFailure());
        }
    }
}

void PacedTransport::finish(RequestId id, Outcome outcome)
{
    const auto node = m_pending.extract(id);
    Pending& pending = *node.mapped();
    pending.watcher->disconnect(this);
    pending.watcher->deleteLater();
    // A future the caller cancelled refuses the result; it still has to be
    // finished, so that it reports finished exactly once.
    [[maybe_unused]] const bool stored = pending.promise.addResult(std::move(outcome));
    pending.promise.finish();
}

std::chrono::milliseconds PacedTransport::pauseLeft() const
{
    const std::uint64_t now = m_clock.nowMilliseconds();
    return std::chrono::milliseconds(m_pausedUntil > now ? m_pausedUntil - now : 0);
}

Failure PacedTransport::pausedFailure() const
{
    Failure failure = Failure::of(FailureKind::RateLimited, QStringLiteral("the service asked for a pause"));
    failure.retryAfterSeconds = static_cast<int>(std::chrono::ceil<std::chrono::seconds>(pauseLeft()).count());
    return failure;
}

} // namespace lmp::core::melometa
