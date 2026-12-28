#include <QSignalSpy>
#include <QTest>

#include <memory>

#include "../core/ModeServiceFixture.h"
#include "core/addon/AddonStatusCheck.h"
#include "ui/addons/AddonsViewModel.h"

using lmp::core::FailureKind;
using lmp::core::addon::AddOutcome;
using lmp::core::addon::AddonStatusCheck;
using lmp::core::mode::SourceMode;
using lmp::test::FakeHttpTransport;
using lmp::test::ModeServiceFixture;
using lmp::ui::AddAddonViewModel;
using lmp::ui::AddonsViewModel;
using lmp::ui::PlaybackAddonModel;
using Status = PlaybackAddonModel::Status;
using Step = AddAddonViewModel::Step;

namespace {

const QString kManifest = QStringLiteral("/manifest");
const QString kMatch = QStringLiteral("/v1/match");

FakeHttpTransport::Outcome manifest()
{
    return FakeHttpTransport::ok(R"({"name":"Example","contract":1,"capabilities":["match","stream","home"],"logo":"/logo.svg"})");
}

FakeHttpTransport::Outcome radioManifest()
{
    return FakeHttpTransport::ok(
        R"({"name":"Radio","contract":1,"capabilities":["stations","stream"],"needsKey":false})");
}

FakeHttpTransport::Outcome keyAccepted()
{
    return FakeHttpTransport::failed(FailureKind::InvalidResponse, 400);
}

} // namespace

// The Addons page and the dialog that adds one.
class AddonsViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cardsSayHowTheAddonsAre();
    void cardsShowTheAddonsLogo();
    void aClosedPageAsksNothing();
    void offlineShowsEveryAddonOffAndAsksNothing();
    void addressesAreShownWithoutTheirScheme();
    void addsAnAddonStepByStep();
    void aLinkAddsTheAddonAtOnce();
    void aRefusedLinkStaysAtTheFirstStep();
    void aLinkWithoutAKeyAddsAnAddonForEverybody();
    void aLinkOfAnUnreachableAddonIsAskedOnce();
    void anAddonForEverybodyAsksForNoKey();
    void onlyAddonsThatFindSongsHaveAnOrder();
    void backKeepsNothingUnderWay();
    void aClosedDialogIgnoresTheAnswer();
    void changesAKey();
    void offlineChangesAKeyWithoutSendingIt();

private:
    QString addAddon(int number);
    [[nodiscard]] QVariant card(int row, PlaybackAddonModel::Role role)
    {
        return m_page->playbackAddons()->index(row).data(role);
    }
    [[nodiscard]] Status status(int row) { return card(row, PlaybackAddonModel::StatusRole).value<Status>(); }
    [[nodiscard]] FakeHttpTransport& transport() { return m_modes->session.transport; }
    [[nodiscard]] AddAddonViewModel& adding() { return *m_page->adding(); }

    std::unique_ptr<ModeServiceFixture> m_modes;
    std::unique_ptr<AddonStatusCheck> m_status;
    std::unique_ptr<AddonsViewModel> m_page;
};

void AddonsViewModelTest::init()
{
    m_page.reset();
    m_status.reset();
    m_modes = std::make_unique<ModeServiceFixture>(true);
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    m_status = std::make_unique<AddonStatusCheck>(
        AddonStatusCheck::Dependencies{m_modes->addons, m_modes->addonClient});
    m_page = std::make_unique<AddonsViewModel>(
        AddonsViewModel::Parts{m_modes->modes, m_modes->addons, *m_status});
}

QString AddonsViewModelTest::addAddon(int number)
{
    transport().script(kMatch, keyAccepted());
    const QString address = QStringLiteral("https://addon%1.example.test").arg(number);
    const auto outcome = ModeServiceFixture::outcomeOf(
        m_modes->addons.add({QStringLiteral("Example"), address, lmp::core::addon::PlaysAnySong | lmp::core::addon::AddonAbility::HomeRows, {}},
                              QStringLiteral("key")));
    return outcome == AddOutcome::Added ? m_modes->addons.addons().last().id : QString();
}

void AddonsViewModelTest::cardsSayHowTheAddonsAre()
{
    const QString id = addAddon(1);
    QCOMPARE(status(0), Status::Unknown);
    QCOMPARE(card(0, PlaybackAddonModel::AbilitiesRole).toStringList(),
             QStringList({QStringLiteral("Plays songs"), QStringLiteral("Home")}));

    m_page->openPage();
    QVERIFY(transport().answer(kManifest, FakeHttpTransport::failed(FailureKind::Network)));
    QTRY_COMPARE(status(0), Status::Unreachable);
    m_page->retryPlaybackAddon(id);
    transport().script(kMatch, keyAccepted());
    QVERIFY(transport().answer(kManifest, manifest()));
    QTRY_COMPARE(status(0), Status::Ready);
    m_page->setPlaybackAddonOn(id, false);
    QCOMPARE(status(0), Status::Off);
}

void AddonsViewModelTest::cardsShowTheAddonsLogo()
{
    addAddon(1);
    QVERIFY(card(0, PlaybackAddonModel::LogoRole).toUrl().isEmpty());

    // An addon added before it had a logo gets it once the page is open.
    const QUrl logo = PlaybackAddonModel::shownLogo(QStringLiteral("https://addon1.example.test/logo.svg"));
    QVERIFY(!logo.isEmpty());
    m_page->openPage();
    QVERIFY(transport().answer(kManifest, manifest()));
    QTRY_COMPARE(card(0, PlaybackAddonModel::LogoRole).toUrl(), logo);

    // Still there while the addons are paused.
    QVERIFY(m_modes->modes.setMode(SourceMode::LocalOnly));
    QCOMPARE(card(0, PlaybackAddonModel::LogoRole).toUrl(), logo);
}

void AddonsViewModelTest::aClosedPageAsksNothing()
{
    addAddon(1);
    QCOMPARE(transport().requestCount(kManifest), 0);
    m_page->openPage();
    QCOMPARE(transport().requestCount(kManifest), 1);
    m_page->closePage();
    addAddon(2);
    QCOMPARE(transport().requestCount(kManifest), 1);
}

void AddonsViewModelTest::offlineShowsEveryAddonOffAndAsksNothing()
{
    addAddon(1);
    QVERIFY(m_modes->modes.setMode(SourceMode::LocalOnly));
    m_page->openPage();
    QCOMPARE(transport().requestCount(kManifest), 0);
    QCOMPARE(status(0), Status::Off);
    QVERIFY(card(0, PlaybackAddonModel::EnabledRole).toBool());

    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    QCOMPARE(transport().requestCount(kManifest), 1);
    QCOMPARE(status(0), Status::Unknown);
}

void AddonsViewModelTest::addressesAreShownWithoutTheirScheme()
{
    QCOMPARE(PlaybackAddonModel::shownAddress(QStringLiteral("http://127.0.0.1:4680")),
             QStringLiteral("127.0.0.1:4680"));
    QCOMPARE(PlaybackAddonModel::shownAddress(QStringLiteral("https://example.test/addon")),
             QStringLiteral("example.test/addon"));
}

void AddonsViewModelTest::addsAnAddonStepByStep()
{
    adding().start();
    QCOMPARE(adding().step(), Step::Address);
    adding().lookUp(QStringLiteral("not an address"));
    QTRY_VERIFY(!adding().error().isEmpty());
    QVERIFY(!adding().busy());
    adding().clearError();
    QVERIFY(adding().error().isEmpty());

    // A second press while the addon is asked does nothing.
    adding().lookUp(QStringLiteral("127.0.0.1:4680"));
    adding().lookUp(QStringLiteral("127.0.0.1:4680"));
    QVERIFY(adding().busy());
    QCOMPARE(transport().requestCount(kManifest), 1);
    QVERIFY(transport().answer(kManifest, manifest()));
    QTRY_COMPARE(adding().step(), Step::Key);
    QCOMPARE(adding().addonName(), QStringLiteral("Example"));
    QCOMPARE(adding().addonAddress(), QStringLiteral("127.0.0.1:4680"));
    QCOMPARE(adding().addonAbilities().size(), 2);
    QCOMPARE(adding().addonLogo(), PlaybackAddonModel::shownLogo(QStringLiteral("http://127.0.0.1:4680/logo.svg")));

    adding().submitKey(QString());
    QTRY_VERIFY(!adding().error().isEmpty());
    QCOMPARE(adding().step(), Step::Key);
    transport().script(kMatch, keyAccepted());
    adding().submitKey(QStringLiteral("key"));
    QVERIFY(adding().error().isEmpty());
    QTRY_COMPARE(adding().step(), Step::Done);
    QCOMPARE(m_page->playbackAddons()->rowCount(), 1);
}

void AddonsViewModelTest::aLinkAddsTheAddonAtOnce()
{
    adding().start();
    // First as if there were no key in the link.
    transport().script(QStringLiteral("/link-key/manifest"), FakeHttpTransport::failed(FailureKind::NotFound, 404));
    transport().script(kManifest, manifest());
    transport().script(kMatch, keyAccepted());
    adding().lookUp(QStringLiteral("http://127.0.0.1:4680/link-key/manifest.json"));
    QTRY_COMPARE(adding().step(), Step::Done);
    QCOMPARE(adding().addonName(), QStringLiteral("Example"));
    QCOMPARE(adding().readyText(), QStringLiteral("Press play on any song."));

    const auto connections = m_modes->addons.connections();
    QCOMPARE(connections.size(), 1);
    QCOMPARE(connections.first().baseUrl, QStringLiteral("http://127.0.0.1:4680"));
    QCOMPARE(connections.first().key, QStringLiteral("link-key"));
}

void AddonsViewModelTest::aRefusedLinkStaysAtTheFirstStep()
{
    adding().start();
    transport().script(QStringLiteral("/old-key/manifest"), FakeHttpTransport::failed(FailureKind::NotFound, 404));
    transport().script(kManifest, manifest());
    transport().script(kMatch, FakeHttpTransport::failed(FailureKind::Unauthorized, 401));
    adding().lookUp(QStringLiteral("http://127.0.0.1:4680/old-key/manifest.json"));
    QTRY_VERIFY(!adding().error().isEmpty());
    QCOMPARE(adding().step(), Step::Address);
    QVERIFY(!adding().busy());
    QVERIFY(adding().addonName().isEmpty());
    QCOMPARE(m_page->playbackAddons()->rowCount(), 0);
}

void AddonsViewModelTest::aLinkWithoutAKeyAddsAnAddonForEverybody()
{
    adding().start();
    transport().script(QStringLiteral("/radio/manifest"), radioManifest());
    adding().lookUp(QStringLiteral("https://example.test/radio/manifest.json"));
    QTRY_COMPARE(adding().step(), Step::Done);
    QCOMPARE(adding().readyText(), QStringLiteral("Plays live radio stations"));
    QCOMPARE(transport().requests.size(), 1);

    const auto connections = m_modes->addons.connections();
    QCOMPARE(connections.size(), 1);
    QCOMPARE(connections.first().baseUrl, QStringLiteral("https://example.test/radio"));
    QVERIFY(connections.first().key.isEmpty());
    QVERIFY(!card(0, PlaybackAddonModel::NeedsKeyRole).toBool());

    // An address alone, whose addon wants a key after all.
    adding().start();
    transport().script(kManifest, manifest());
    adding().lookUp(QStringLiteral("https://example.test/manifest.json"));
    QTRY_COMPARE(adding().step(), Step::Key);
    QVERIFY(adding().needsKey());
}

void AddonsViewModelTest::aLinkOfAnUnreachableAddonIsAskedOnce()
{
    adding().start();
    adding().lookUp(QStringLiteral("http://127.0.0.1:4680/link-key/manifest.json"));
    QVERIFY(transport().answer(QStringLiteral("/link-key/manifest"), FakeHttpTransport::failed(FailureKind::Network)));
    QTRY_VERIFY(!adding().error().isEmpty());
    QCOMPARE(transport().requests.size(), 1);
    QCOMPARE(adding().step(), Step::Address);
}

void AddonsViewModelTest::anAddonForEverybodyAsksForNoKey()
{
    adding().start();
    transport().script(kManifest, radioManifest());
    adding().lookUp(QStringLiteral("127.0.0.1:4680"));
    QTRY_COMPARE(adding().step(), Step::Key);
    QVERIFY(!adding().needsKey());
    adding().submitKey(QString());
    QTRY_COMPARE(adding().step(), Step::Done);
    QCOMPARE(m_page->playbackAddons()->rowCount(), 1);
}

void AddonsViewModelTest::onlyAddonsThatFindSongsHaveAnOrder()
{
    QVERIFY(ModeServiceFixture::outcomeOf(m_modes->addons.add(
        {QStringLiteral("Radio"), QStringLiteral("https://radio.example.test"),
         lmp::core::addon::AddonAbility::Stations | lmp::core::addon::AddonAbility::Stream, {}, false}, QString())));
    addAddon(1);
    const auto isFirst = [this](int row) { return card(row, PlaybackAddonModel::AskedFirstRole).toBool(); };
    QVERIFY(!isFirst(0) && !isFirst(1));
    QCOMPARE(card(0, PlaybackAddonModel::AbilitiesRole).toStringList(), QStringList{QStringLiteral("Live radio")});

    addAddon(2);
    QVERIFY(!isFirst(0) && isFirst(1) && !isFirst(2));
}

void AddonsViewModelTest::backKeepsNothingUnderWay()
{
    adding().start();
    transport().script(kManifest, manifest());
    adding().lookUp(QStringLiteral("127.0.0.1:4680"));
    QTRY_COMPARE(adding().step(), Step::Key);
    adding().submitKey(QStringLiteral("key"));
    adding().back();
    QCOMPARE(adding().step(), Step::Address);
    QVERIFY(!adding().busy());
    QVERIFY(transport().answer(kMatch, keyAccepted()));
    QTest::qWait(20);
    QCOMPARE(adding().step(), Step::Address);
    QVERIFY(adding().error().isEmpty());
    QCOMPARE(m_page->playbackAddons()->rowCount(), 0);
}

void AddonsViewModelTest::aClosedDialogIgnoresTheAnswer()
{
    adding().start();
    adding().lookUp(QStringLiteral("127.0.0.1:4680"));
    adding().cancel();
    adding().start();
    QVERIFY(transport().answer(kManifest, manifest()));
    QTest::qWait(20);
    QCOMPARE(adding().step(), Step::Address);
    QVERIFY(adding().addonName().isEmpty());
    QVERIFY(!adding().busy());
}

void AddonsViewModelTest::changesAKey()
{
    const QString id = addAddon(1);
    QSignalSpy keyChanged(&adding(), &AddAddonViewModel::keyChanged);
    adding().startKeyChange(id);
    QCOMPARE(adding().step(), Step::Key);
    QVERIFY(adding().changesKey());
    QCOMPARE(adding().addonName(), QStringLiteral("Example"));

    transport().script(kMatch, FakeHttpTransport::failed(FailureKind::Unauthorized, 401));
    adding().submitKey(QStringLiteral("wrong"));
    QTRY_VERIFY(!adding().error().isEmpty());
    QCOMPARE(keyChanged.count(), 0);

    transport().script(kMatch, keyAccepted());
    adding().submitKey(QStringLiteral("other"));
    QTRY_COMPARE(keyChanged.count(), 1);
    QCOMPARE(m_modes->addons.connections().first().key, QStringLiteral("other"));

    adding().start();
    QVERIFY(!adding().changesKey());
}

void AddonsViewModelTest::offlineChangesAKeyWithoutSendingIt()
{
    const QString id = addAddon(1);
    QVERIFY(m_modes->modes.setMode(SourceMode::LocalOnly));
    const qsizetype sent = transport().requests.size();
    QSignalSpy keyChanged(&adding(), &AddAddonViewModel::keyChanged);
    adding().startKeyChange(id);
    adding().submitKey(QStringLiteral("other"));
    QTRY_COMPARE(keyChanged.count(), 1);
    QCOMPARE(transport().requests.size(), sent);
}

QTEST_GUILESS_MAIN(AddonsViewModelTest)
#include "tst_addons_view_model.moc"
