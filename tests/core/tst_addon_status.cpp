#include <QSignalSpy>
#include <QTest>

#include <chrono>
#include <memory>

#include "ModeServiceFixture.h"
#include "core/addon/AddonStatusCheck.h"

using lmp::core::FailureKind;
using lmp::core::addon::AddOutcome;
using lmp::core::addon::AddonStatus;
using lmp::core::addon::AddonStatusCheck;
using lmp::core::addon::KeyCheck;
using lmp::test::FakeHttpTransport;
using lmp::test::ModeServiceFixture;

namespace {

const QString kManifest = QStringLiteral("/manifest");
const QString kMatch = QStringLiteral("/v1/match");

FakeHttpTransport::Outcome manifest(const QByteArray& contract = "1")
{
    return FakeHttpTransport::ok(R"({"name":"Example","contract":)" + contract + R"(,"capabilities":["match","stream"]})");
}

FakeHttpTransport::Outcome keyAccepted()
{
    return FakeHttpTransport::failed(FailureKind::InvalidResponse, 400);
}

} // namespace

// Whether the addons on the open page answer.
class AddonStatusTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void asksOnlyWhileActive();
    void saysHowEachAddonAnswers();
    void asksAgainOnlyAfterAWhile();
    void askAgainDoesNotWait();
    void aSlowAnswerShowsChecking();
    void switchedOffAddonsAreNotAsked();
    void switchingOffEndsTheQuestion();
    void anotherKeyIsAskedAtOnce();
    void aMissingKeyIsAWrongKey();
    void answersForRemovedAddonsAreDropped();
    void nothingMoreIsSentOnceInactive();
    void answersBringTheLogoUpToDate();
    void theManifestIsEnoughForAnAddonThatFindsNoSongs();
    void anAddonForEverybodyIsAskedWithoutAKey();

private:
    // Adds an addon with a made-up address, without asking it.
    QString addAddon(int number);
    void answerReady();
    [[nodiscard]] FakeHttpTransport& transport() { return m_modes->session.transport; }
    [[nodiscard]] int asked() { return transport().requestCount(kManifest); }

    std::unique_ptr<ModeServiceFixture> m_modes;
    std::unique_ptr<AddonStatusCheck> m_check;
    std::chrono::steady_clock::time_point m_now;
    QString m_id;
};

void AddonStatusTest::init()
{
    m_check.reset();
    m_modes = std::make_unique<ModeServiceFixture>(true);
    m_now = std::chrono::steady_clock::now();
    m_check = std::make_unique<AddonStatusCheck>(
        AddonStatusCheck::Dependencies{m_modes->addons, m_modes->addonClient, [this]() { return m_now; }});
    m_id = addAddon(1);
}

QString AddonStatusTest::addAddon(int number)
{
    transport().script(kMatch, keyAccepted());
    const QString address = QStringLiteral("https://addon%1.example.test").arg(number);
    const auto outcome = ModeServiceFixture::outcomeOf(
        m_modes->addons.add({QStringLiteral("Example"), address, lmp::core::addon::PlaysAnySong, {}}, QStringLiteral("key")));
    return outcome == AddOutcome::Added ? m_modes->addons.addons().last().id : QString();
}

void AddonStatusTest::answerReady()
{
    QVERIFY(transport().answer(kManifest, manifest()));
    QTRY_COMPARE(transport().waitingCount(kMatch), 1);
    QVERIFY(transport().answer(kMatch, keyAccepted()));
    QTRY_COMPARE(m_check->status(m_id), AddonStatus::Ready);
}

void AddonStatusTest::asksOnlyWhileActive()
{
    QVERIFY(!m_id.isEmpty());
    QCOMPARE(asked(), 0);
    QCOMPARE(m_check->status(m_id), AddonStatus::Unknown);
    m_check->askAgain(m_id);
    QCOMPARE(asked(), 0);

    m_check->setActive(true);
    QCOMPARE(asked(), 1);
    QCOMPARE(m_check->status(m_id), AddonStatus::Unknown);
    answerReady();
    QVERIFY(!addAddon(2).isEmpty());
    QCOMPARE(asked(), 2);
}

void AddonStatusTest::saysHowEachAddonAnswers()
{
    m_check->setActive(true);
    QVERIFY(transport().answer(kManifest, FakeHttpTransport::failed(FailureKind::Network)));
    QTRY_COMPARE(m_check->status(m_id), AddonStatus::Unreachable);

    m_check->askAgain(m_id);
    QVERIFY(transport().answer(kManifest, manifest("2")));
    m_check->askAgain(m_id);
    QTRY_COMPARE(m_check->status(m_id), AddonStatus::Unreachable);
    QCOMPARE(transport().waitingCount(kMatch), 0);

    transport().script(kMatch, FakeHttpTransport::failed(FailureKind::Forbidden, 403));
    m_check->askAgain(m_id);
    QVERIFY(transport().answer(kManifest, manifest()));
    QTRY_COMPARE(m_check->status(m_id), AddonStatus::WrongKey);

    m_check->askAgain(m_id);
    answerReady();
}

void AddonStatusTest::asksAgainOnlyAfterAWhile()
{
    m_check->setActive(true);
    answerReady();
    m_check->setActive(false);
    QCOMPARE(m_check->status(m_id), AddonStatus::Ready);
    m_now += AddonStatusCheck::MinimumInterval - std::chrono::seconds(1);
    m_check->setActive(true);
    QCOMPARE(asked(), 1);

    m_now += std::chrono::seconds(1);
    m_check->setActive(false);
    QCOMPARE(asked(), 1);
    m_check->setActive(true);
    QCOMPARE(asked(), 2);
    // The last answer stands until the next one.
    QCOMPARE(m_check->status(m_id), AddonStatus::Ready);
}

void AddonStatusTest::askAgainDoesNotWait()
{
    m_check->setActive(true);
    m_check->askAgain(m_id);
    QCOMPARE(asked(), 1);
    answerReady();
    m_check->askAgain(m_id);
    QCOMPARE(asked(), 2);
}

void AddonStatusTest::aSlowAnswerShowsChecking()
{
    QSignalSpy changed(m_check.get(), &AddonStatusCheck::changed);
    m_check->setActive(true);
    QCOMPARE(changed.count(), 0);
    QTRY_COMPARE(m_check->status(m_id), AddonStatus::Checking);
    QCOMPARE(changed.count(), 1);
    answerReady();
}

void AddonStatusTest::switchedOffAddonsAreNotAsked()
{
    m_modes->addons.setEnabled(m_id, false);
    m_check->setActive(true);
    QCOMPARE(asked(), 0);
    m_modes->addons.setEnabled(m_id, true);
    QCOMPARE(asked(), 1);
    answerReady();

    // Off and on again soon after shows the last answer.
    m_modes->addons.setEnabled(m_id, false);
    m_modes->addons.setEnabled(m_id, true);
    QCOMPARE(asked(), 1);
    QCOMPARE(m_check->status(m_id), AddonStatus::Ready);
}

void AddonStatusTest::switchingOffEndsTheQuestion()
{
    m_check->setActive(true);
    const qsizetype sent = transport().requests.size();
    m_modes->addons.setEnabled(m_id, false);
    QVERIFY(transport().answer(kManifest, manifest()));
    QTest::qWait(20);
    QCOMPARE(transport().requests.size(), sent);
}

void AddonStatusTest::anotherKeyIsAskedAtOnce()
{
    m_check->setActive(true);
    QVERIFY(ModeServiceFixture::outcomeOf(
                m_modes->addons.changeKey(m_id, QStringLiteral("other"), KeyCheck::Skip)) == AddOutcome::Added);
    QCOMPARE(asked(), 2);

    // The answer to the old question says nothing about the new key.
    QVERIFY(transport().answer(kManifest, FakeHttpTransport::failed(FailureKind::Network)));
    QTest::qWait(20);
    QCOMPARE(m_check->status(m_id), AddonStatus::Unknown);
    answerReady();
    QCOMPARE(transport().requests.last().header("Authorization"), QByteArrayLiteral("Bearer other"));
}

void AddonStatusTest::aMissingKeyIsAWrongKey()
{
    m_modes->session.credentials.values.clear();
    m_check->setActive(true);
    QCOMPARE(m_check->status(m_id), AddonStatus::WrongKey);
    QCOMPARE(asked(), 0);
}

void AddonStatusTest::answersForRemovedAddonsAreDropped()
{
    m_check->setActive(true);
    QSignalSpy changed(m_check.get(), &AddonStatusCheck::changed);
    QVERIFY(m_modes->addons.remove(m_id));
    QVERIFY(transport().answer(kManifest, manifest()));
    QTest::qWait(20);
    QCOMPARE(transport().waitingCount(kMatch), 0);
    QCOMPARE(m_check->status(m_id), AddonStatus::Unknown);
    QCOMPARE(changed.count(), 0);
}

void AddonStatusTest::nothingMoreIsSentOnceInactive()
{
    m_check->setActive(true);
    m_check->setActive(false);
    const qsizetype sent = transport().requests.size();
    QVERIFY(transport().answer(kManifest, manifest()));
    QTest::qWait(20);
    QCOMPARE(transport().requests.size(), sent);
    QCOMPARE(m_check->status(m_id), AddonStatus::Unknown);

    // The question that was dropped is asked again.
    m_check->setActive(true);
    QCOMPARE(asked(), 2);
}

void AddonStatusTest::answersBringTheLogoUpToDate()
{
    const auto logo = [this]() { return m_modes->addons.addons().first().logoUrl; };
    const auto answerWith = [this](const QByteArray& logoField) {
        return transport().answer(kManifest, FakeHttpTransport::ok(
            R"({"name":"Example","contract":1,"capabilities":["match","stream"])" + logoField + "}"));
    };
    QVERIFY(logo().isEmpty());

    m_check->setActive(true);
    QVERIFY(answerWith(R"(,"logo":"/logo.svg")"));
    QTRY_COMPARE(logo(), QStringLiteral("https://addon1.example.test/logo.svg"));
    // The changed list doesn't ask the addon a second time.
    QTRY_COMPARE(transport().waitingCount(kMatch), 1);
    QCOMPARE(asked(), 1);
    QVERIFY(transport().answer(kMatch, keyAccepted()));
    QTRY_COMPARE(m_check->status(m_id), AddonStatus::Ready);

    // Out of reach, it keeps the logo it had; it goes when the addon drops it.
    m_check->askAgain(m_id);
    QVERIFY(transport().answer(kManifest, FakeHttpTransport::failed(FailureKind::Network)));
    QTRY_COMPARE(m_check->status(m_id), AddonStatus::Unreachable);
    QVERIFY(!logo().isEmpty());
    m_check->askAgain(m_id);
    QVERIFY(answerWith({}));
    QTRY_VERIFY(logo().isEmpty());
}

void AddonStatusTest::theManifestIsEnoughForAnAddonThatFindsNoSongs()
{
    const auto lyrics = FakeHttpTransport::ok(R"({"name":"Lyrics","contract":1,"capabilities":["lyrics"]})");
    m_check->setActive(true);
    QVERIFY(transport().answer(kManifest, lyrics));
    QTRY_COMPARE(m_check->status(m_id), AddonStatus::Ready);

    m_check->askAgain(m_id);
    QVERIFY(transport().answer(kManifest, FakeHttpTransport::failed(FailureKind::Unauthorized, 401)));
    QTRY_COMPARE(m_check->status(m_id), AddonStatus::WrongKey);
    QCOMPARE(transport().waitingCount(kMatch), 0);
}

void AddonStatusTest::anAddonForEverybodyIsAskedWithoutAKey()
{
    QVERIFY(m_modes->addons.removeAll());
    const auto added = ModeServiceFixture::outcomeOf(m_modes->addons.add(
        {QStringLiteral("Radio"), QStringLiteral("https://radio.example.test"), lmp::core::addon::PlaysAnySong, {}, false},
        QString()));
    QVERIFY(added == AddOutcome::Added);
    m_id = m_modes->addons.addons().first().id;

    m_check->setActive(true);
    QVERIFY(transport().answer(kManifest, FakeHttpTransport::ok(
        R"({"name":"Radio","contract":1,"capabilities":["match","stream"],"needsKey":false})")));
    QTRY_COMPARE(m_check->status(m_id), AddonStatus::Ready);
    QVERIFY(transport().requests.last().header("Authorization").isEmpty());
    QCOMPARE(transport().waitingCount(kMatch), 0);

    // Its owner asks for a key from now on.
    m_check->askAgain(m_id);
    QVERIFY(transport().answer(kManifest, manifest()));
    QTRY_COMPARE(m_check->status(m_id), AddonStatus::WrongKey);
}

QTEST_GUILESS_MAIN(AddonStatusTest)
#include "tst_addon_status.moc"
