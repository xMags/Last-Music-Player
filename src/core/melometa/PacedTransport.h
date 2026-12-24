#pragma once

#include "core/async/Result.h"
#include "core/net/HttpMessage.h"
#include "core/net/IHttpTransport.h"

#include <QByteArray>
#include <QFuture>
#include <QObject>
#include <QtGlobal>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>

namespace lmp::core {
class PlaybackClock;
class PlaybackTimer;
} // namespace lmp::core

namespace lmp::core::melometa {

// Sends the requests to one free public service at the pace it asks for.
//
// Requests start in the order they came, at least `interval` apart and at
// most two at a time. A 429 or 503 pauses the whole queue for the service's
// Retry-After, or for a wait that doubles each time when it names none. The
// refused request is tried again after a short pause; when the pause is
// longer than anyone would wait in front of the app, it and every other
// request fail with RateLimited until the pause is over.
//
// Cancelling a returned future takes the request out of the queue, or aborts
// it when it was sent already. A continuation made with then() has a future
// of its own: keep and cancel the one send() returned.
//
// Threading: lives on one thread and is used only there; futures finish
// there, exactly once. Pending futures finish as Cancelled when this is
// destroyed. The transport and the clock must outlive it.
class PacedTransport final : public QObject, public net::IHttpTransport {
    Q_OBJECT

public:
    struct Dependencies {
        net::IHttpTransport& transport;
        PlaybackClock& clock;
        // Names the app to the service, as its rules ask.
        QByteArray userAgent;
        std::chrono::milliseconds interval{std::chrono::seconds(1)};
    };

    explicit PacedTransport(const Dependencies& dependencies, QObject* parent = nullptr);
    ~PacedTransport() override;

    PacedTransport(const PacedTransport&) = delete;
    PacedTransport& operator=(const PacedTransport&) = delete;

    [[nodiscard]] QFuture<Result<net::HttpResponse>> send(const net::HttpRequest& request) override;

    static constexpr std::size_t MaxInFlight = 2;
    static constexpr int MaxAttempts = 3;
    static constexpr std::chrono::milliseconds FirstBackOff{std::chrono::seconds(2)};
    static constexpr std::chrono::milliseconds LongestBackOff{std::chrono::minutes(1)};
    // The longest pause a request waits through instead of failing.
    static constexpr std::chrono::milliseconds LongestWait{std::chrono::seconds(10)};

private:
    using Outcome = Result<net::HttpResponse>;
    using RequestId = quint64;
    struct Pending;

    void startNext();
    void start(RequestId id);
    void onAnswer(RequestId id, const Outcome& outcome);
    void onCancelled(RequestId id);
    void pauseAfter(const Failure& refusal);
    void failQueued();
    void finish(RequestId id, Outcome outcome);
    [[nodiscard]] std::chrono::milliseconds pauseLeft() const;
    [[nodiscard]] Failure pausedFailure() const;

    net::IHttpTransport& m_transport;
    PlaybackClock& m_clock;
    QByteArray m_userAgent;
    std::chrono::milliseconds m_interval;
    std::unique_ptr<PlaybackTimer> m_timer;

    std::map<RequestId, std::unique_ptr<Pending>> m_pending;
    std::deque<RequestId> m_queue;
    RequestId m_lastId = 0;
    // Clock times, in milliseconds.
    std::uint64_t m_nextStart = 0;
    std::uint64_t m_pausedUntil = 0;
    // Refusals since the last answer.
    int m_refusals = 0;
};

} // namespace lmp::core::melometa
