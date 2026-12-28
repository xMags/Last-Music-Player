#include <QBuffer>
#include <QImage>
#include <QSignalSpy>
#include <QTest>

#include <cmath>
#include <memory>

#include "../core/ModeServiceFixture.h"
#include "core/addon/AddonStatusCheck.h"
#include "ui/addons/AddonCardColours.h"
#include "ui/addons/AddonCardPictures.h"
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

QByteArray pictureOf(const QColor& colour)
{
    QImage picture(32, 32, QImage::Format_RGB32);
    picture.fill(colour);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    picture.save(&buffer, "PNG");
    return bytes;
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
    void cardsTakeTheColourOfTheLogo();
    void cardColoursAreDark();
    void addonsHavePicturesOfTheirOwn();
    void aClosedPageAsksNothing();
    void onlyThisPcShowsEveryAddonOffAndAsksNothing();
    void theSummaryCountsWhatIsOn();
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
    [[nodiscard]] QStringList abilities(int row)
    {
        QStringList labels;
        for (const QVariant& ability : card(row, PlaybackAddonModel::AbilitiesRole).toList()) {
            labels.append(ability.toMap().value(QStringLiteral("label")).toString());
        }
        return labels;
    }
    [[nodiscard]] Status status(int row) { return card(row, PlaybackAddonModel::StatusRole).value<Status>(); }
    [[nodiscard]] FakeHttpTransport& transport() { return m_modes->session.transport; }
    [[nodiscard]] AddAddonViewModel& adding() { return *m_page->adding(); }

    std::unique_ptr<ModeServiceFixture> m_modes;
    std::unique_ptr<AddonStatusCheck> m_status;
    std::unique_ptr<AddonsViewModel> m_page;
    // What a logo looks like; none can be loaded while this is empty.
    QByteArray m_logo;
    int m_logoRequests = 0;
};

void AddonsViewModelTest::init()
{
    m_page.reset();
    m_status.reset();
    m_modes = std::make_unique<ModeServiceFixture>();
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    m_status = std::make_unique<AddonStatusCheck>(
        AddonStatusCheck::Dependencies{m_modes->addons, m_modes->addonClient});
    m_page = std::make_unique<AddonsViewModel>(
        AddonsViewModel::Parts{m_modes->modes, m_modes->addons, *m_status, [this](const QString&) {
                                   ++m_logoRequests;
                                   using Logo = lmp::core::Result<QByteArray>;
                                   return QtFuture::makeReadyValueFuture(
                                       m_logo.isEmpty() ? Logo(lmp::core::Failure{.kind = FailureKind::Network})
                                                        : Logo(m_logo));
                               }});
    m_logo.clear();
    m_logoRequests = 0;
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
    QCOMPARE(abilities(0), QStringList{QStringLiteral("Home")});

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

void AddonsViewModelTest::cardsTakeTheColourOfTheLogo()
{
    addAddon(1);
    const auto colour = [this] { return card(0, PlaybackAddonModel::ColourRole).value<QColor>(); };
    const QColor plain = colour();
    QVERIFY(plain.isValid());

    // The addon is away: its logo is asked for again once the addon answers.
    m_page->openPage();
    QVERIFY(transport().answer(kManifest, manifest()));
    QTRY_VERIFY(m_logoRequests > 0);
    QCOMPARE(colour(), plain);

    m_logo = pictureOf(QColor(200, 30, 60));
    QTest::qWait(0);
    m_page->closePage();
    m_page->openPage();
    QTRY_COMPARE(colour(), lmp::ui::AddonCardColours::cardColour(m_logo));

    // Known from now on.
    const int requests = m_logoRequests;
    m_page->closePage();
    m_page->openPage();
    QCOMPARE(m_logoRequests, requests);
}

void AddonsViewModelTest::cardColoursAreDark()
{
    for (const QColor& logo : {QColor(200, 30, 60), QColor(240, 220, 40), QColor(120, 240, 200), QColor(30, 40, 220)}) {
        const QColor colour = lmp::ui::AddonCardColours::cardColour(pictureOf(logo));
        QVERIFY(colour.lightnessF() < 0.2F);
        QVERIFY(std::abs(colour.hslHueF() - logo.hslHueF()) < 0.02F);
    }
    const QColor plain = lmp::ui::AddonCardColours::cardColour(pictureOf(Qt::white));
    QVERIFY(plain.isValid() && plain.lightnessF() < 0.25F);
}

void AddonsViewModelTest::addonsHavePicturesOfTheirOwn()
{
    const QStringList four{QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")};
    const QHash<QString, QStringList> pictures = lmp::ui::addonCardPictures(four);
    QSet<QString> large;
    for (const QString& id : four) {
        QCOMPARE(pictures.value(id).size(), 3);
        large.insert(pictures.value(id).at(1));
    }
    QCOMPARE(large.size(), 4);

    // The order of the list changes nothing, and there can be more addons than sets.
    QCOMPARE(lmp::ui::addonCardPictures({four.rbegin(), four.rend()}), pictures);
    QCOMPARE(lmp::ui::addonCardPictures(four + QStringList{QStringLiteral("e"), QStringLiteral("f")}).size(), 6);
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

void AddonsViewModelTest::theSummaryCountsWhatIsOn()
{
    QSignalSpy changed(m_page.get(), &AddonsViewModel::changed);
    QCOMPARE(m_page->summary(), QStringLiteral("2 on"));
    const QString id = addAddon(1);
    QVERIFY(changed.count() >= 1);
    QCOMPARE(m_page->summary(), QStringLiteral("3 on"));
    m_page->setPlaybackAddonOn(id, false);
    m_page->setRadiometaOn(false);
    QCOMPARE(m_page->summary(), QStringLiteral("1 on"));
    m_page->setMelometaOn(false);
    QCOMPARE(m_page->summary(), QStringLiteral("All off"));
    QVERIFY(!m_page->anyOn());

    m_page->setMelometaOn(true);
    QVERIFY(m_page->anyOn());
    m_modes->modes.setOnlyThisPc(true);
    QCOMPARE(m_page->summary(), QStringLiteral("Paused"));
    QVERIFY(!m_page->anyOn());
}

void AddonsViewModelTest::onlyThisPcShowsEveryAddonOffAndAsksNothing()
{
    addAddon(1);
    QVERIFY(m_modes->modes.setMode(SourceMode::LocalOnly));
    m_page->openPage();
    QCOMPARE(transport().requestCount(kManifest), 0);
    QCOMPARE(status(0), Status::Off);
    QVERIFY(m_modes->addons.addons().first().enabled);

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
    const auto sentence = [this](int row) { return card(row, PlaybackAddonModel::SentenceRole).toString(); };
    QCOMPARE(sentence(0), QStringLiteral("Plays live radio stations."));
    QCOMPARE(sentence(1), QStringLiteral("Plays the songs you find."));
    QCOMPARE(abilities(0), QStringList{QStringLiteral("Live radio")});

    addAddon(2);
    QCOMPARE(sentence(0), QStringLiteral("Plays live radio stations."));
    QCOMPARE(sentence(1), QStringLiteral("Asked first when you play a song."));
    QCOMPARE(sentence(2), QStringLiteral("Asked when the ones above don't have a song."));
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
