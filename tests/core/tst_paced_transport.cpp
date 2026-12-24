#include <QFuture>
#include <QObject>
#include <QTest>
#include <QUrl>

#include <chrono>
#include <memory>
#include <optional>

#include "FakeHttpTransport.h"
#include "FakePlaybackClock.h"
#include "core/melometa/PacedTransport.h"

using lmp::core::Failure;
using lmp::core::FailureKind;
using lmp::core::melometa::PacedTransport;
using lmp::core::net::HttpRequest;
using lmp::test::FakeHttpTransport;

namespace {

constexpr int kTooManyRequests = 429;

[[nodiscard]] HttpRequest requestTo(const QString& path)
{
    HttpRequest request;
    request.url = QUrl(QStringLiteral("https://service.example.test") + path);
    request.timeout = std::chrono::seconds(10);
    request.maxResponseBytes = 1024;
    return request;
}

[[nodiscard]] FakeHttpTransport::Outcome refusal(std::optional<int> retryAfterSeconds = std::nullopt)
{
    Failure failure = Failure::of(FailureKind::RateLimited, QStringLiteral("slow down"), kTooManyRequests);
    failure.retryAfterSeconds = retryAfterSeconds;
    return failure;
}

} // namespace

// The pace, the pauses and the cancelling of requests to a free service, on
// a clock the test moves itself.
class PacedTransportTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void startsRequestsOneIntervalApart();
    void keepsAtMostTwoInFlight();
    void namesTheApp();
    void waitsForRetryAfterThenTriesAgain();
    void backOffDoublesWithoutRetryAfter();
    void longPauseFailsEverythingAtOnce();
    void otherFailuresAreNotRetried();
    void cancellingAQueuedRequestNeverSendsIt();
    void cancellingASentRequestFreesItsPlace();
    void destructionFinishesPendingRequests();

private:
    [[nodiscard]] int sent(const QString& path) const { return m_network->requestCount(path); }

    std::unique_ptr<FakeHttpTransport> m_network;
    std::unique_ptr<FakePlaybackClock> m_clock;
    std::unique_ptr<PacedTransport> m_paced;
};

void PacedTransportTest::init()
{
    m_network = std::make_unique<FakeHttpTransport>();
    m_clock = std::make_unique<FakePlaybackClock>();
    m_paced = std::make_unique<PacedTransport>(PacedTransport::Dependencies{
        .transport = *m_network,
        .clock = *m_clock,
        .userAgent = QByteArrayLiteral("TestApp/1.0"),
    });
}

void PacedTransportTest::cleanup()
{
    m_paced.reset();
    m_clock.reset();
    m_network.reset();
}

void PacedTransportTest::startsRequestsOneIntervalApart()
{
    m_network->script(QStringLiteral("/a"), FakeHttpTransport::ok("a"));
    m_network->script(QStringLiteral("/b"), FakeHttpTransport::ok("b"));
    const auto first = m_paced->send(requestTo(QStringLiteral("/a")));
    const auto second = m_paced->send(requestTo(QStringLiteral("/b")));

    QTRY_VERIFY(first.isFinished());
    QCOMPARE(first.result().value().body, QByteArray("a"));
    m_clock->advance(999);
    QCOMPARE(sent(QStringLiteral("/b")), 0);
    m_clock->advance(1);
    QCOMPARE(sent(QStringLiteral("/b")), 1);
    QTRY_VERIFY(second.isFinished());
}

void PacedTransportTest::keepsAtMostTwoInFlight()
{
    const auto first = m_paced->send(requestTo(QStringLiteral("/a")));
    const auto second = m_paced->send(requestTo(QStringLiteral("/b")));
    const auto third = m_paced->send(requestTo(QStringLiteral("/c")));
    m_clock->advance(5000);
    QCOMPARE(sent(QStringLiteral("/b")), 1);
    QCOMPARE(sent(QStringLiteral("/c")), 0);

    QVERIFY(m_network->answer(QStringLiteral("/a"), FakeHttpTransport::ok("a")));
    QTRY_COMPARE(sent(QStringLiteral("/c")), 1);
}

void PacedTransportTest::namesTheApp()
{
    const auto answer = m_paced->send(requestTo(QStringLiteral("/a")));
    QCOMPARE(m_network->requests.constFirst().header("User-Agent"), QByteArray("TestApp/1.0"));
}

void PacedTransportTest::waitsForRetryAfterThenTriesAgain()
{
    m_network->script(QStringLiteral("/a"), refusal(5));
    m_network->script(QStringLiteral("/a"), FakeHttpTransport::ok("a"));
    const auto first = m_paced->send(requestTo(QStringLiteral("/a")));
    const auto second = m_paced->send(requestTo(QStringLiteral("/b")));
    QTest::qWait(0);

    // The pause holds the other requests too.
    m_clock->advance(4999);
    QCOMPARE(sent(QStringLiteral("/a")), 1);
    QCOMPARE(sent(QStringLiteral("/b")), 0);
    m_clock->advance(1);
    QCOMPARE(sent(QStringLiteral("/a")), 2);
    QTRY_VERIFY(first.isFinished());
    QVERIFY(first.result().isOk());
}

void PacedTransportTest::backOffDoublesWithoutRetryAfter()
{
    for (int attempt = 0; attempt < PacedTransport::MaxAttempts; ++attempt) {
        m_network->script(QStringLiteral("/a"), refusal());
    }
    const auto answer = m_paced->send(requestTo(QStringLiteral("/a")));
    QTest::qWait(0);
    m_clock->advance(1999);
    QCOMPARE(sent(QStringLiteral("/a")), 1);
    m_clock->advance(1);
    QCOMPARE(sent(QStringLiteral("/a")), 2);
    QTest::qWait(0);
    m_clock->advance(3999);
    QCOMPARE(sent(QStringLiteral("/a")), 2);
    m_clock->advance(1);
    QCOMPARE(sent(QStringLiteral("/a")), 3);

    // The last attempt's refusal is the answer.
    QTRY_VERIFY(answer.isFinished());
    QCOMPARE(answer.result().failure().kind, FailureKind::RateLimited);
}

void PacedTransportTest::longPauseFailsEverythingAtOnce()
{
    m_network->script(QStringLiteral("/a"), refusal(120));
    const auto first = m_paced->send(requestTo(QStringLiteral("/a")));
    const auto queued = m_paced->send(requestTo(QStringLiteral("/b")));
    QTRY_VERIFY(first.isFinished());
    QTRY_VERIFY(queued.isFinished());
    QCOMPARE(queued.result().failure().kind, FailureKind::RateLimited);

    const auto during = m_paced->send(requestTo(QStringLiteral("/c")));
    QVERIFY(during.isFinished());
    QCOMPARE(during.result().failure().retryAfterSeconds, std::optional<int>(120));

    m_clock->advance(120'000);
    const auto after = m_paced->send(requestTo(QStringLiteral("/c")));
    QCOMPARE(sent(QStringLiteral("/c")), 1);
}

void PacedTransportTest::otherFailuresAreNotRetried()
{
    m_network->script(QStringLiteral("/a"), FakeHttpTransport::failed(FailureKind::NotFound, 404));
    const auto answer = m_paced->send(requestTo(QStringLiteral("/a")));
    QTRY_VERIFY(answer.isFinished());
    QCOMPARE(answer.result().failure().kind, FailureKind::NotFound);
    m_clock->advance(60'000);
    QCOMPARE(sent(QStringLiteral("/a")), 1);
}

void PacedTransportTest::cancellingAQueuedRequestNeverSendsIt()
{
    const auto first = m_paced->send(requestTo(QStringLiteral("/a")));
    auto older = m_paced->send(requestTo(QStringLiteral("/older")));
    const auto newer = m_paced->send(requestTo(QStringLiteral("/newer")));
    older.cancel();
    QTRY_VERIFY(older.isFinished());

    // The newer one takes its turn; no second is lost on the older.
    m_clock->advance(1000);
    QCOMPARE(sent(QStringLiteral("/older")), 0);
    QCOMPARE(sent(QStringLiteral("/newer")), 1);
}

void PacedTransportTest::cancellingASentRequestFreesItsPlace()
{
    auto first = m_paced->send(requestTo(QStringLiteral("/a")));
    const auto second = m_paced->send(requestTo(QStringLiteral("/b")));
    const auto third = m_paced->send(requestTo(QStringLiteral("/c")));
    m_clock->advance(3000);
    QCOMPARE(sent(QStringLiteral("/c")), 0);
    first.cancel();
    QTRY_COMPARE(sent(QStringLiteral("/c")), 1);

    // Its late answer reaches nobody.
    QVERIFY(m_network->answer(QStringLiteral("/a"), FakeHttpTransport::ok("late")));
    QVERIFY(first.isCanceled());
}

void PacedTransportTest::destructionFinishesPendingRequests()
{
    const auto sentRequest = m_paced->send(requestTo(QStringLiteral("/a")));
    const auto queued = m_paced->send(requestTo(QStringLiteral("/b")));
    m_paced.reset();
    QVERIFY(sentRequest.isFinished());
    QVERIFY(queued.isFinished());
    QCOMPARE(queued.result().failure().kind, FailureKind::Cancelled);
}

QTEST_GUILESS_MAIN(PacedTransportTest)
#include "tst_paced_transport.moc"
