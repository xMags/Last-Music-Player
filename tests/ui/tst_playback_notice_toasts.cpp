#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTest>

#include <memory>

#include "../core/ModeServiceFixture.h"
#include "../core/PlayerFixture.h"
#include "ui/player/PlaybackNoticeToasts.h"
#include "ui/toasts/ToastQueue.h"

using lmp::core::FailureKind;
using lmp::core::Track;
using lmp::core::mode::SourceMode;
using lmp::ui::PlaybackNoticeToasts;
using lmp::ui::ToastQueue;

// What the user is told when an online song does not play, by music source.
class PlaybackNoticeToastsTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void withoutAnAddonTheSongAsksForASource();
    void anAddonsFaultIsNamed_data();
    void anAddonsFaultIsNamed();
    void otherModesKeepTheirWords();
    void aStationAsksForRadiometa();
    void aFileThatIsGoneIsNamed();

private:
    // The toast after an online song failed to play for `reason`.
    [[nodiscard]] QString toastAfter(FailureKind reason,
                                     const QString& address = QStringLiteral("https://music.example.test/1"));

    std::unique_ptr<PlayerFixture> m_fixture;
    std::unique_ptr<lmp::test::ModeServiceFixture> m_modes;
    std::unique_ptr<lmp::core::PlayerController> m_player;
    std::unique_ptr<ToastQueue> m_toasts;
    std::unique_ptr<PlaybackNoticeToasts> m_notices;
};

void PlaybackNoticeToastsTest::init()
{
    m_fixture = std::make_unique<PlayerFixture>();
    QVERIFY(m_fixture->ok());
    m_modes = std::make_unique<lmp::test::ModeServiceFixture>();
    m_modes->modes.start();
    m_player = m_fixture->makeController();
    m_toasts = std::make_unique<ToastQueue>();
    m_notices = std::make_unique<PlaybackNoticeToasts>(*m_player, m_modes->modes, *m_toasts);
}

void PlaybackNoticeToastsTest::cleanup()
{
    m_notices.reset();
    m_toasts.reset();
    m_player.reset();
    m_modes.reset();
    m_fixture.reset();
}

QString PlaybackNoticeToastsTest::toastAfter(FailureKind reason, const QString& address)
{
    Track online;
    online.title = QStringLiteral("Blue Sky (Official Video)");
    online.sourceKind = QStringLiteral("remote");
    online.sourceUrl = address;
    m_fixture->resolver.broken.insert(online.sourceUrl);
    m_fixture->resolver.brokenKind = reason;
    m_player->playTrack(online);
    settle();
    return m_toasts->count() > 0 ? m_toasts->index(0).data(ToastQueue::TextRole).toString() : QString();
}

void PlaybackNoticeToastsTest::aFileThatIsGoneIsNamed()
{
    // Also with addons on: a file of this PC has nothing to do with them.
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    Track local = m_fixture->song(QStringLiteral("Blue Sky"));
    m_fixture->resolver.broken.insert(local.sourceUrl);
    m_fixture->resolver.broken.insert(local.filePath);
    m_fixture->resolver.brokenKind = FailureKind::NotFound;
    m_player->playTrack(local);
    settle();
    QCOMPARE(m_toasts->count(), 1);
    QCOMPARE(m_toasts->index(0).data(ToastQueue::TextRole).toString(),
             QStringLiteral("\"Blue Sky\" isn't on this PC any more."));
}

void PlaybackNoticeToastsTest::withoutAnAddonTheSongAsksForASource()
{
    QSignalSpy needed(m_notices.get(), &PlaybackNoticeToasts::playbackSourceNeeded);
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    QCOMPARE(toastAfter(FailureKind::NotAvailable), QString());
    QCOMPARE(needed.count(), 1);
}

void PlaybackNoticeToastsTest::anAddonsFaultIsNamed_data()
{
    QTest::addColumn<FailureKind>("reason");
    QTest::addColumn<QString>("words");
    QTest::newRow("no key") << FailureKind::NotAvailable << QStringLiteral("key of your playback addon is missing");
    QTest::newRow("wrong key") << FailureKind::Unauthorized << QStringLiteral("doesn't accept its key");
    QTest::newRow("no answer") << FailureKind::Network << QStringLiteral("didn't answer");
    QTest::newRow("not found") << FailureKind::NotFound << QStringLiteral("No playable source for \"Blue Sky\"");
}

void PlaybackNoticeToastsTest::anAddonsFaultIsNamed()
{
    QFETCH(FailureKind, reason);
    QFETCH(QString, words);
    QSignalSpy needed(m_notices.get(), &PlaybackNoticeToasts::playbackSourceNeeded);
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    m_modes->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong);
    const QString toast = toastAfter(reason);
    QVERIFY2(toast.contains(words), qPrintable(toast));
    QCOMPARE(needed.count(), 0);
}

void PlaybackNoticeToastsTest::otherModesKeepTheirWords()
{
    m_modes->modes.setOnlyThisPc(true);
    QSignalSpy needed(m_notices.get(), &PlaybackNoticeToasts::playbackSourceNeeded);
    QCOMPARE(toastAfter(FailureKind::NotAvailable), QStringLiteral("Select a remote integration to play this track."));
    QCOMPARE(toastAfter(FailureKind::Network), QStringLiteral("No playable source for \"Blue Sky\"."));
    QCOMPARE(needed.count(), 0);
}

void PlaybackNoticeToastsTest::aStationAsksForRadiometa()
{
    QSignalSpy needed(m_notices.get(), &PlaybackNoticeToasts::playbackSourceNeeded);
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    const QString station =
        QStringLiteral("https://radiometa.addon.invalid/stations/960cf833-0601-11e8-ae97-52543be04c81");
    QCOMPARE(toastAfter(FailureKind::NotAvailable, station),
             QStringLiteral("Switch on Radiometa under Addons to play this station."));
    QCOMPARE(needed.count(), 0);
}

QTEST_GUILESS_MAIN(PlaybackNoticeToastsTest)
#include "tst_playback_notice_toasts.moc"
