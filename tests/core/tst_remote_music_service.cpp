#include <QFuture>
#include <QObject>
#include <QString>
#include <QTest>

#include "ModeServiceFixture.h"
#include "core/catalog/CatalogClient.h"
#include "core/remote/RemoteMusicService.h"

using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::core::mode::SourceMode;
using lmp::test::FakeHttpTransport;

namespace {

template <typename T>
[[nodiscard]] Result<T> resultOf(const QFuture<Result<T>>& future)
{
    if (!QTest::qWaitFor([&future]() { return future.isFinished(); }, 3000)) {
        return lmp::core::Failure::of(FailureKind::Unknown, QStringLiteral("did not finish"));
    }
    return future.result();
}

struct Fixture {
    Fixture()
        : catalog(modes.session.client)
        , remoteMusic({.mode = modes.modes,
                       .session = modes.session.service,
                       .account = modes.session.client,
                       .catalog = catalog})
    {
    }

    [[nodiscard]] int requests() const { return static_cast<int>(modes.session.transport.requests.size()); }

    lmp::test::ModeServiceFixture modes;
    lmp::core::catalog::CatalogClient catalog;
    lmp::core::remote::RemoteMusicService remoteMusic;
};

lmp::core::Track song()
{
    lmp::core::Track track;
    track.title = QStringLiteral("One");
    track.artist = QStringLiteral("Artist");
    track.sourceKind = QStringLiteral("remote");
    track.sourceUrl = QStringLiteral("https://music.example.test/1");
    track.durationSeconds = 200;
    return track;
}

} // namespace

// The remote facade: the account service in Account mode, nothing in the others.
class RemoteMusicServiceTest : public QObject {
    Q_OBJECT

private slots:
    void otherModesSendNothing_data();
    void otherModesSendNothing();
    void accountModeAsksTheAccountService();
    void answersForAnOlderScopeAreCancelled();
    void rejectedAccountSessionSignsOut();
};

void RemoteMusicServiceTest::otherModesSendNothing_data()
{
    QTest::addColumn<SourceMode>("mode");
    QTest::newRow("LocalOnly") << SourceMode::LocalOnly;
    QTest::newRow("Addons") << SourceMode::Addons;
}

void RemoteMusicServiceTest::otherModesSendNothing()
{
    QFETCH(SourceMode, mode);
    Fixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.modes.setMode(mode));
    const int before = fixture.requests();
    QCOMPARE(resultOf(fixture.remoteMusic.search(QStringLiteral("a"))).failure().kind, FailureKind::NotAvailable);
    QCOMPARE(resultOf(fixture.remoteMusic.related(song())).failure().kind, FailureKind::NotAvailable);
    QCOMPARE(resultOf(fixture.remoteMusic.resolve(song().sourceUrl)).failure().kind, FailureKind::NotAvailable);
    QCOMPARE(resultOf(fixture.remoteMusic.lyrics({})).failure().kind, FailureKind::NotAvailable);
    QCOMPARE(resultOf(fixture.remoteMusic.importCollection(QStringLiteral("https://music.example.test/l")))
                 .failure()
                 .kind,
             FailureKind::NotAvailable);
    lmp::core::account::LibraryArtistIdentity album;
    album.name = QStringLiteral("Album");
    QCOMPARE(resultOf(fixture.remoteMusic.albumDetail(album)).failure().kind, FailureKind::NotAvailable);
    QCOMPARE(fixture.requests(), before);
    QCOMPARE(fixture.remoteMusic.scopeKey().isEmpty(), mode == SourceMode::LocalOnly);
}

void RemoteMusicServiceTest::accountModeAsksTheAccountService()
{
    Fixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.validate(QStringLiteral("a")));
    QVERIFY(fixture.modes.modes.setMode(SourceMode::Account));
    fixture.modes.session.transport.script(QStringLiteral("/v1/music/search"), FakeHttpTransport::ok("{\"results\":[]}"));
    fixture.modes.session.transport.script(QStringLiteral("/v1/music/lyrics"), FakeHttpTransport::ok("{\"found\":false}"));
    const Result<QByteArray> found = resultOf(fixture.remoteMusic.search(QStringLiteral("a b")));
    QVERIFY(found.isOk());
    const auto& search = fixture.modes.session.transport.requests.last();
    QCOMPARE(search.url.path(), QStringLiteral("/v1/music/search"));
    QCOMPARE(search.header("Authorization"), QByteArray("Bearer bearer-a"));
    QVERIFY(resultOf(fixture.remoteMusic.lyrics(lmp::core::lyrics::lyricsQueryFor(song()))).isOk());
    QCOMPARE(fixture.modes.session.transport.requests.last().url.path(), QStringLiteral("/v1/music/lyrics"));
    QVERIFY(fixture.remoteMusic.scopeKey().startsWith(QStringLiteral("account:")));
}

void RemoteMusicServiceTest::answersForAnOlderScopeAreCancelled()
{
    Fixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.validate(QStringLiteral("a")));
    QVERIFY(fixture.modes.modes.setMode(SourceMode::Account));
    // The search waits for its answer; the mode changes meanwhile.
    QFuture<Result<QByteArray>> pending = fixture.remoteMusic.search(QStringLiteral("a"));
    QVERIFY(fixture.modes.modes.setMode(SourceMode::LocalOnly));
    QVERIFY(fixture.modes.session.transport.answer(QStringLiteral("/v1/music/search"),
                                                   FakeHttpTransport::ok("{\"results\":[]}")));
    const Result<QByteArray> answer = resultOf(pending);
    QVERIFY(!answer.isOk());
    QCOMPARE(answer.failure().kind, FailureKind::Cancelled);
}

void RemoteMusicServiceTest::rejectedAccountSessionSignsOut()
{
    Fixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.validate(QStringLiteral("a")));
    QVERIFY(fixture.modes.modes.setMode(SourceMode::Account));
    fixture.modes.session.transport.script(QStringLiteral("/v1/music/search"),
                                           FakeHttpTransport::failed(FailureKind::Unauthorized, 401));
    QCOMPARE(resultOf(fixture.remoteMusic.search(QStringLiteral("a"))).failure().kind, FailureKind::Unauthorized);
    QTRY_COMPARE(fixture.modes.session.service.state(), lmp::core::account::AccountSessionState::SignedOut);
}

QTEST_GUILESS_MAIN(RemoteMusicServiceTest)
#include "tst_remote_music_service.moc"
