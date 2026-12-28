#include <QTest>

#include <memory>

#include "ModeServiceFixture.h"
#include "core/settings/SettingKeys.h"

using lmp::core::FailureKind;
using lmp::core::addon::AddonAbilities;
using lmp::core::addon::AddonAbility;
using lmp::core::addon::AddOutcome;
using lmp::core::addon::AddonLookup;
using lmp::core::addon::FoundAddon;
using lmp::core::addon::KeyCheck;
using lmp::test::FakeHttpTransport;
using lmp::test::ModeServiceFixture;

namespace {

const QString kManifest = QStringLiteral("/manifest");
const QString kMatch = QStringLiteral("/v1/match");
const QString kAddress = QStringLiteral("http://127.0.0.1:4680");
const QString kKey = QStringLiteral("key a");
const FoundAddon kFound{QStringLiteral("Example addon"), kAddress, lmp::core::addon::PlaysAnySong | AddonAbility::HomeRows, kAddress + QStringLiteral("/logo.svg")};

FakeHttpTransport::Outcome manifest(const QByteArray& body = R"({"name":"Example addon","contract":1,"capabilities":["match","stream","home"],"logo":"/logo.svg"})")
{
    return FakeHttpTransport::ok(body);
}

// A search without a title is refused, with a key that is accepted.
FakeHttpTransport::Outcome keyAccepted()
{
    return FakeHttpTransport::failed(FailureKind::InvalidResponse, 400);
}

FakeHttpTransport::Outcome keyRefused()
{
    return FakeHttpTransport::failed(FailureKind::Unauthorized, 401);
}

} // namespace

// Adding a playback addon in two steps, and giving one another key.
class AddonAddingTest : public QObject {
    Q_OBJECT

private slots:
    void init() { m_modes = std::make_unique<ModeServiceFixture>(true); }
    void lookUpFindsTheAddonWithoutAKey();
    void lookUpNamesAnAddonWithoutANameByItsHost();
    void lookUpSaysWhatIsWrong();
    void addKeepsTheAddonOnceItTakesTheKey();
    void addSaysWhatIsWrong();
    void nothingIsKeptAfterCancelling();
    void aNewerLookUpEndsTheOneBefore();
    void changeKeyKeepsEverythingElse();
    void changeKeySaysWhatIsWrong();
    void aRemovedAddonGetsNoKey();
    void movesBothWays();
    void anAddonForEverybodyIsKeptWithoutAKey();
    void anAddonThatFindsNoSongsTestsItsKeyOnTheManifest();
    void anAddonKeptBySomeOlderVersionStillPlays();

private:
    [[nodiscard]] std::optional<AddOutcome> problemAt(const QString& address)
    {
        const auto lookup = ModeServiceFixture::outcomeOf(addons().lookUp(address));
        return lookup ? lookup->problem : AddOutcome::Busy;
    }
    [[nodiscard]] AddOutcome add(const FoundAddon& addon, const QString& key = kKey)
    {
        return ModeServiceFixture::outcomeOf(addons().add(addon, key)).value_or(AddOutcome::Cancelled);
    }
    [[nodiscard]] AddOutcome changeKey(const QString& id, const QString& key, KeyCheck check = KeyCheck::Ask)
    {
        return ModeServiceFixture::outcomeOf(addons().changeKey(id, key, check)).value_or(AddOutcome::Cancelled);
    }
    void addExample()
    {
        transport().script(kMatch, keyAccepted());
        QCOMPARE(add(kFound), AddOutcome::Added);
    }
    [[nodiscard]] bool nothingKept() const
    {
        return m_modes->addons.addons().isEmpty() && m_modes->session.credentials.values.isEmpty();
    }
    [[nodiscard]] FakeHttpTransport& transport() { return m_modes->session.transport; }
    [[nodiscard]] lmp::core::addon::AddonList& addons() { return m_modes->addons; }

    std::unique_ptr<ModeServiceFixture> m_modes;
};

void AddonAddingTest::lookUpFindsTheAddonWithoutAKey()
{
    transport().script(kManifest, manifest());
    const auto lookup = ModeServiceFixture::outcomeOf(addons().lookUp(QStringLiteral(" 127.0.0.1:4680/ ")));
    QVERIFY(lookup);
    QVERIFY(!lookup->problem);
    QCOMPARE(lookup->addon.name, kFound.name);
    QCOMPARE(lookup->addon.baseUrl, kAddress);
    QCOMPARE(lookup->addon.abilities, kFound.abilities);
    QCOMPARE(lookup->addon.logoUrl, kFound.logoUrl);
    QCOMPARE(transport().requests.size(), 1);
    QVERIFY(transport().requests.first().header("Authorization").isEmpty());
    QVERIFY(nothingKept());
}

void AddonAddingTest::lookUpNamesAnAddonWithoutANameByItsHost()
{
    transport().script(kManifest, manifest(R"({"contract":1,"capabilities":["match","stream"]})"));
    const auto lookup = ModeServiceFixture::outcomeOf(addons().lookUp(kAddress));
    QVERIFY(lookup);
    QCOMPARE(lookup->addon.name, QStringLiteral("127.0.0.1"));
    QCOMPARE(lookup->addon.abilities, lmp::core::addon::PlaysAnySong);
}

void AddonAddingTest::lookUpSaysWhatIsWrong()
{
    QCOMPARE(problemAt(QString()), AddOutcome::InvalidAddress);
    QCOMPARE(problemAt(QStringLiteral("http://far.example.test")), AddOutcome::InvalidAddress);
    QVERIFY(transport().requests.isEmpty());

    transport().script(kManifest, FakeHttpTransport::failed(FailureKind::Network));
    QCOMPARE(problemAt(kAddress), AddOutcome::Unreachable);
    transport().script(kManifest, FakeHttpTransport::failed(FailureKind::NotFound, 404));
    QCOMPARE(problemAt(kAddress), AddOutcome::NotAnAddon);
    transport().script(kManifest, manifest("<html></html>"));
    QCOMPARE(problemAt(kAddress), AddOutcome::NotAnAddon);
    transport().script(kManifest, manifest(R"({"contract":2,"capabilities":["match","stream"]})"));
    QCOMPARE(problemAt(kAddress), AddOutcome::Unsupported);
    // Neither does anything without the other half.
    transport().script(kManifest, manifest(R"({"contract":1,"capabilities":["match"]})"));
    QCOMPARE(problemAt(kAddress), AddOutcome::Unsupported);
    transport().script(kManifest, manifest(R"({"contract":1,"capabilities":["stream","prepare"]})"));
    QCOMPARE(problemAt(kAddress), AddOutcome::Unsupported);
}

void AddonAddingTest::addKeepsTheAddonOnceItTakesTheKey()
{
    transport().script(kMatch, keyAccepted());
    QCOMPARE(add(kFound, QStringLiteral("  key a ")), AddOutcome::Added);
    QCOMPARE(transport().requests.last().header("Authorization"), QByteArrayLiteral("Bearer key a"));
    QCOMPARE(addons().addons().size(), 1);
    QCOMPARE(addons().addons().first().name, kFound.name);
    QCOMPARE(addons().addons().first().abilities, kFound.abilities);
    QCOMPARE(addons().connections().first().key, kKey);
}

void AddonAddingTest::addSaysWhatIsWrong()
{
    QCOMPARE(add(kFound, QStringLiteral(" ")), AddOutcome::MissingKey);
    QCOMPARE(add(kFound, QStringLiteral("a\nb")), AddOutcome::WrongKey);
    QVERIFY(transport().requests.isEmpty());

    transport().script(kMatch, keyRefused());
    QCOMPARE(add(kFound), AddOutcome::WrongKey);
    transport().script(kMatch, FakeHttpTransport::failed(FailureKind::Network));
    QCOMPARE(add(kFound), AddOutcome::Unreachable);

    m_modes->session.credentials.failWrite = true;
    transport().script(kMatch, keyAccepted());
    QCOMPARE(add(kFound), AddOutcome::StorageFailed);
    m_modes->session.credentials.failWrite = false;

    QVERIFY(m_modes->session.gate.closeAdmissions());
    transport().script(kMatch, keyAccepted());
    QCOMPARE(add(kFound), AddOutcome::Busy);
    m_modes->session.gate.reopen();
    QVERIFY(nothingKept());
}

void AddonAddingTest::nothingIsKeptAfterCancelling()
{
    QFuture<AddonLookup> lookup = addons().lookUp(kAddress);
    addons().cancelAdding();
    QVERIFY(transport().answer(kManifest, manifest()));
    QCOMPARE(ModeServiceFixture::outcomeOf(lookup)->problem, AddOutcome::Cancelled);

    QFuture<AddOutcome> adding = addons().add(kFound, kKey);
    addons().cancelAdding();
    QVERIFY(transport().answer(kMatch, keyAccepted()));
    QCOMPARE(ModeServiceFixture::outcomeOf(adding), AddOutcome::Cancelled);
    QVERIFY(nothingKept());
}

void AddonAddingTest::aNewerLookUpEndsTheOneBefore()
{
    QFuture<AddonLookup> older = addons().lookUp(kAddress);
    QFuture<AddonLookup> newer = addons().lookUp(kAddress);
    QVERIFY(transport().answer(kManifest, manifest()));
    QVERIFY(transport().answer(kManifest, manifest()));
    QCOMPARE(ModeServiceFixture::outcomeOf(older)->problem, AddOutcome::Cancelled);
    QVERIFY(!ModeServiceFixture::outcomeOf(newer)->problem);
}

void AddonAddingTest::changeKeyKeepsEverythingElse()
{
    addExample();
    const QString id = addons().addons().first().id;
    addons().setEnabled(id, false);
    const auto before = addons().addons();
    int changes = 0;
    connect(&addons(), &lmp::core::addon::AddonList::changed, this, [&changes]() { ++changes; });

    transport().script(kMatch, keyAccepted());
    QCOMPARE(changeKey(id, QStringLiteral("key b")), AddOutcome::Added);
    QCOMPARE(addons().addons(), before);
    QCOMPARE(changes, 1);

    // Without a check nothing is sent.
    const qsizetype sent = transport().requests.size();
    QCOMPARE(changeKey(id, QStringLiteral("key c"), KeyCheck::Skip), AddOutcome::Added);
    QCOMPARE(transport().requests.size(), sent);
    addons().setEnabled(id, true);
    QCOMPARE(addons().connections().first().key, QStringLiteral("key c"));
}

void AddonAddingTest::changeKeySaysWhatIsWrong()
{
    addExample();
    const QString id = addons().addons().first().id;
    QCOMPARE(changeKey(id, QString()), AddOutcome::MissingKey);
    transport().script(kMatch, keyRefused());
    QCOMPARE(changeKey(id, QStringLiteral("key b")), AddOutcome::WrongKey);
    transport().script(kMatch, FakeHttpTransport::failed(FailureKind::Timeout));
    QCOMPARE(changeKey(id, QStringLiteral("key b")), AddOutcome::Unreachable);
    QCOMPARE(addons().connections().first().key, kKey);

    QFuture<AddOutcome> change = addons().changeKey(id, QStringLiteral("key b"), KeyCheck::Ask);
    addons().cancelAdding();
    QVERIFY(transport().answer(kMatch, keyAccepted()));
    QCOMPARE(ModeServiceFixture::outcomeOf(change), AddOutcome::Cancelled);
    QCOMPARE(addons().connections().first().key, kKey);
}

void AddonAddingTest::aRemovedAddonGetsNoKey()
{
    addExample();
    const QString id = addons().addons().first().id;
    QFuture<AddOutcome> change = addons().changeKey(id, QStringLiteral("key b"), KeyCheck::Ask);
    QVERIFY(addons().remove(id));
    QVERIFY(transport().answer(kMatch, keyAccepted()));
    QCOMPARE(ModeServiceFixture::outcomeOf(change), AddOutcome::StorageFailed);
    QVERIFY(nothingKept());
}

void AddonAddingTest::movesBothWays()
{
    addExample();
    transport().script(kMatch, keyAccepted());
    QCOMPARE(add({QStringLiteral("Second"), QStringLiteral("https://second.example.test"), kFound.abilities, {}}),
             AddOutcome::Added);
    const QString first = addons().addons().first().id;

    addons().moveUp(first);
    QCOMPARE(addons().addons().first().id, first);
    addons().moveDown(first);
    QCOMPARE(addons().addons().last().id, first);
    addons().moveDown(first);
    QCOMPARE(addons().addons().last().id, first);
    addons().moveUp(first);
    QCOMPARE(addons().addons().first().id, first);
}

void AddonAddingTest::anAddonForEverybodyIsKeptWithoutAKey()
{
    addExample();
    transport().script(kManifest, manifest(
        R"({"name":"Radio","contract":1,"capabilities":["stations","stream"],"needsKey":false})"));
    const auto lookup = ModeServiceFixture::outcomeOf(addons().lookUp(kAddress));
    QVERIFY(lookup && !lookup->problem);
    QVERIFY(!lookup->addon.needsKey);

    // The address had an addon with a key before; the key goes.
    const qsizetype sent = transport().requests.size();
    QCOMPARE(add(lookup->addon, QString()), AddOutcome::Added);
    QCOMPARE(transport().requests.size(), sent);
    QVERIFY(m_modes->session.credentials.values.isEmpty());
    QCOMPARE(addons().connections().size(), 1);
    QVERIFY(addons().connections().first().key.isEmpty());

    const lmp::core::addon::AddonList again({m_modes->session.settings, m_modes->session.secrets,
                                             m_modes->addonClient, m_modes->session.gate});
    QCOMPARE(again.addons(), addons().addons());
    QVERIFY(!again.addons().first().needsKey);
    QVERIFY(addons().removeAll());
}

void AddonAddingTest::anAddonThatFindsNoSongsTestsItsKeyOnTheManifest()
{
    FoundAddon lyrics = kFound;
    lyrics.abilities = AddonAbility::Lyrics;
    transport().script(kManifest, keyRefused());
    QCOMPARE(add(lyrics), AddOutcome::WrongKey);
    QVERIFY(nothingKept());

    transport().script(kManifest, manifest(R"({"contract":1,"capabilities":["lyrics"]})"));
    QCOMPARE(add(lyrics), AddOutcome::Added);
    QCOMPARE(transport().requests.last().header("Authorization"), QByteArrayLiteral("Bearer key a"));
    QCOMPARE(transport().requestCount(kMatch), 0);
}

void AddonAddingTest::anAddonKeptBySomeOlderVersionStillPlays()
{
    const QByteArray stored =
        R"([{"id":"a","name":"Old","address":"https://old.example.test","abilities":["stations"]}])";
    m_modes->session.settings.setString(lmp::core::settings::keys::PlaybackAddons, QString::fromUtf8(stored));
    const lmp::core::addon::AddonList again({m_modes->session.settings, m_modes->session.secrets,
                                             m_modes->addonClient, m_modes->session.gate});
    QCOMPARE(again.addons().size(), 1);
    QVERIFY(again.addons().first().needsKey);
    QCOMPARE(again.addons().first().abilities,
             lmp::core::addon::PlaysAnySong | AddonAbility::Prepare | AddonAbility::Stations);
}

QTEST_GUILESS_MAIN(AddonAddingTest)
#include "tst_addon_adding.moc"
