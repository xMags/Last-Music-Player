#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <algorithm>
#include <memory>

#include "../core/ModeServiceFixture.h"
#include "core/addon/AddonStatusCheck.h"
#include "ui/addons/AddonsViewModel.h"
#include "ui/images/PlaceholderArtImageProvider.h"
#include "ui/motion/MotionEffects.h"
#include "ui/shell/AppRoot.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

using lmp::core::FailureKind;
using lmp::core::addon::AddOutcome;
using lmp::core::mode::SourceMode;
using lmp::test::FakeHttpTransport;
using lmp::test::ModeServiceFixture;

namespace {

const QString kManifest = QStringLiteral("/manifest");
const QString kMatch = QStringLiteral("/v1/match");

constexpr char PageQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    width: 900
    height: 1400
    visible: true
    AddonsPage {
        anchors.fill: parent
    }
    Component.onCompleted: Motion.reduced = true
}
)";

FakeHttpTransport::Outcome manifest()
{
    return FakeHttpTransport::ok(
        R"({"name":"Example","contract":1,"capabilities":["match","stream","home"],"logo":"/logo.svg"})");
}

FakeHttpTransport::Outcome keyAccepted()
{
    return FakeHttpTransport::failed(FailureKind::InvalidResponse, 400);
}

// The visible item with this text.
QQuickItem* findText(QQuickItem* root, const QString& text)
{
    if (!root->isVisible()) {
        return nullptr;
    }
    if (root->property("text").toString() == text) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = findText(child, text)) {
            return found;
        }
    }
    return nullptr;
}

// The visible item with this object name.
QQuickItem* findNamed(QQuickItem* root, const QString& name)
{
    if (!root->isVisible()) {
        return nullptr;
    }
    if (root->objectName() == name) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = findNamed(child, name)) {
            return found;
        }
    }
    return nullptr;
}

// Whether the picture of the addon with this name is showing, not a drawing.
bool showsLogo(const QQuickItem* root, const QString& addonName)
{
    if (!root->isVisible()) {
        return false;
    }
    if (root->property("artworkId").toString() == addonName && root->property("loaded").toBool()) {
        return true;
    }
    const QList<QQuickItem*> children = root->childItems();
    return std::any_of(children.cbegin(), children.cend(),
                       [&addonName](const QQuickItem* child) { return showsLogo(child, addonName); });
}

// Has a picture for every address.
class AnyPictureProvider : public QQuickImageProvider {
public:
    AnyPictureProvider()
        : QQuickImageProvider(QQuickImageProvider::Image)
    {
    }
    QImage requestImage(const QString&, QSize* size, const QSize&) override
    {
        QImage picture(64, 64, QImage::Format_RGB32);
        picture.fill(Qt::red);
        *size = picture.size();
        return picture;
    }
};

QFuture<lmp::core::Result<QByteArray>> noPicture(const QString&)
{
    return QtFuture::makeReadyValueFuture(
        lmp::core::Result<QByteArray>(lmp::core::Failure{.kind = FailureKind::NotFound}));
}

QPoint centreOf(const QQuickItem* item)
{
    return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
}

} // namespace

// The Addons page as the user works it.
class AddonsPageTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void theKeyboardAddsAnAddon();
    void theKeyboardAddsAnAddonForEverybody();
    void theAddonsLogoShowsInTheDialogAndOnItsCard();
    void escapeEndsTheRequest();
    void backReturnsToTheAddress();
    void theCardsStandOneUnderAnother();
    void aCardOffersWhatHelps();
    void pausedSaysWhatBringsTheAddonsBack();

private:
    [[nodiscard]] QQuickItem* find(const QString& text) { return findText(m_window->contentItem(), text); }
    void click(const QString& text)
    {
        QTRY_VERIFY(find(text));
        QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, centreOf(find(text)));
    }
    void type(const char* text)
    {
        for (const char* key = text; *key != '\0'; ++key) {
            QTest::keyClick(m_window.get(), *key);
        }
    }
    void openAddDialog()
    {
        click(QStringLiteral("Add addon"));
        QTRY_VERIFY(isTyping());
    }
    // A field has the keyboard.
    [[nodiscard]] bool isTyping() const
    {
        const QQuickItem* focused = m_window->activeFocusItem();
        return focused != nullptr && focused->property("echoMode").isValid();
    }
    void addAddon(int number);
    [[nodiscard]] FakeHttpTransport& transport() { return m_modes->session.transport; }

    lmp::ui::MotionEffects m_effects;
    std::unique_ptr<ModeServiceFixture> m_modes;
    std::unique_ptr<lmp::core::addon::AddonStatusCheck> m_status;
    std::unique_ptr<lmp::ui::AddonsViewModel> m_addons;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
};

void AddonsPageTest::init()
{
    QTest::failOnWarning(QRegularExpression(QStringLiteral("^qrc:|TypeError|ReferenceError")));
    m_modes = std::make_unique<ModeServiceFixture>();
    QVERIFY(m_modes->modes.setMode(SourceMode::Addons));
    m_status = std::make_unique<lmp::core::addon::AddonStatusCheck>(
        lmp::core::addon::AddonStatusCheck::Dependencies{m_modes->addons, m_modes->addonClient});
    m_addons = std::make_unique<lmp::ui::AddonsViewModel>(
        lmp::ui::AddonsViewModel::Parts{m_modes->modes, m_modes->addons, *m_status, &noPicture});
    m_app = std::make_unique<lmp::ui::AppRoot>(
        lmp::ui::AppRoot::Parts{.addons = m_addons.get(), .effects = &m_effects});
    lmp::ui::AppRoot::registerInstance(m_app.get());
    m_engine = std::make_unique<QQmlEngine>();
    // The engine takes ownership of the providers.
    m_engine->addImageProvider(QStringLiteral("artwork"), std::make_unique<AnyPictureProvider>().release());
    m_engine->addImageProvider(QString(lmp::ui::PlaceholderArtImageProvider::ProviderId),
                               std::make_unique<lmp::ui::PlaceholderArtImageProvider>().release());
    QQmlComponent component(m_engine.get());
    component.setData(PageQml, QUrl());
    m_window.reset(qobject_cast<QQuickWindow*>(component.create()));
    QVERIFY2(m_window, qPrintable(component.errorString()));
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
}

void AddonsPageTest::cleanup()
{
    m_window.reset();
    m_engine.reset();
    m_app.reset();
    m_addons.reset();
    m_status.reset();
}

void AddonsPageTest::addAddon(int number)
{
    transport().script(kMatch, keyAccepted());
    const QString address = QStringLiteral("https://addon%1.example.test").arg(number);
    QCOMPARE(ModeServiceFixture::outcomeOf(m_modes->addons.add(
                 {QStringLiteral("Addon %1").arg(number), address, lmp::core::addon::PlaysAnySong, {}},
                 QStringLiteral("key"))),
             AddOutcome::Added);
}

void AddonsPageTest::theKeyboardAddsAnAddon()
{
    openAddDialog();
    QVERIFY(find(QStringLiteral("Continue")));
    transport().script(kManifest, manifest());
    type("127.0.0.1:4680");
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(find(QStringLiteral("Back")));
    QVERIFY(find(QStringLiteral("Fills Home with charts, moods and genres")));

    // Without a key the step says so, until something is typed.
    const QString missing = QStringLiteral("Enter the addon's key.");
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(find(missing));
    type("abc");
    QTRY_VERIFY(!find(missing));

    transport().script(kMatch, keyAccepted());
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(find(QStringLiteral("Example is ready")));
    QCOMPARE(m_modes->addons.connections().first().key, QStringLiteral("abc"));
    QTest::keyClick(m_window.get(), Qt::Key_Space);
    QTRY_VERIFY(!find(QStringLiteral("Example is ready")));
    QVERIFY(find(QStringLiteral("Add addon")));
}

void AddonsPageTest::theKeyboardAddsAnAddonForEverybody()
{
    openAddDialog();
    transport().script(kManifest, FakeHttpTransport::ok(
        R"({"name":"Radio","contract":1,"capabilities":["stations","stream"],"needsKey":false})"));
    type("127.0.0.1:4680");
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(find(QStringLiteral("Back")));
    QVERIFY(!find(QStringLiteral("Key")));
    QVERIFY(find(QStringLiteral("Only add an addon you run yourself or trust.")));

    // Nothing to type, so the button has the keyboard.
    QTest::keyClick(m_window.get(), Qt::Key_Space);
    QTRY_VERIFY(find(QStringLiteral("Radio is ready")));
    QVERIFY(find(QStringLiteral("Plays live radio stations")));
    QTest::keyClick(m_window.get(), Qt::Key_Space);
    QTRY_VERIFY(!find(QStringLiteral("Radio is ready")));

    // Its card has no key to change.
    const QQuickItem* more = findNamed(m_window->contentItem(), QStringLiteral("addonMenuButton"));
    QVERIFY(more != nullptr);
    QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, centreOf(more));
    QTRY_VERIFY(find(QStringLiteral("Remove")));
    QVERIFY(!find(QStringLiteral("Change key")));
}

void AddonsPageTest::theAddonsLogoShowsInTheDialogAndOnItsCard()
{
    // One without a logo keeps its drawing.
    addAddon(1);
    QTRY_VERIFY(find(QStringLiteral("Addon 1")));
    QVERIFY(!showsLogo(m_window->contentItem(), QStringLiteral("Addon 1")));

    click(QStringLiteral("Add addon"));
    QTRY_VERIFY(isTyping());
    transport().script(kManifest, manifest());
    type("127.0.0.1:4680");
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(find(QStringLiteral("Back")));
    QTRY_VERIFY(showsLogo(m_window->contentItem(), QStringLiteral("Example")));

    transport().script(kMatch, keyAccepted());
    type("abc");
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(find(QStringLiteral("Example is ready")));
    QTest::keyClick(m_window.get(), Qt::Key_Space);
    QTRY_VERIFY(!find(QStringLiteral("Example is ready")));
    QTRY_VERIFY(showsLogo(m_window->contentItem(), QStringLiteral("Example")));
    QVERIFY(!showsLogo(m_window->contentItem(), QStringLiteral("Addon 1")));
}

void AddonsPageTest::escapeEndsTheRequest()
{
    openAddDialog();
    QVERIFY(find(QStringLiteral("Continue")));
    type("127.0.0.1:4680");
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QCOMPARE(transport().waitingCount(kManifest), 1);
    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_VERIFY(!find(QStringLiteral("Continue")));

    openAddDialog();
    QVERIFY(find(QStringLiteral("Continue")));
    QVERIFY(transport().answer(kManifest, manifest()));
    QTest::qWait(50);
    QVERIFY(find(QStringLiteral("Continue")));
    QVERIFY(!find(QStringLiteral("Back")));
}

void AddonsPageTest::backReturnsToTheAddress()
{
    openAddDialog();
    QVERIFY(find(QStringLiteral("Continue")));
    transport().script(kManifest, manifest());
    type("127.0.0.1:4680");
    click(QStringLiteral("Continue"));
    click(QStringLiteral("Back"));
    QTRY_VERIFY(find(QStringLiteral("Continue")));
    QVERIFY(find(QStringLiteral("127.0.0.1:4680")));
}

void AddonsPageTest::theCardsStandOneUnderAnother()
{
    addAddon(1);
    addAddon(2);
    const auto placeOf = [this](const QString& text) { return find(text)->mapToScene(QPointF()); };
    for (const int width : {900, 560}) {
        m_window->setWidth(width);
        QTRY_VERIFY(find(QStringLiteral("Addon 2")));
        QTRY_VERIFY(placeOf(QStringLiteral("Addon 2")).y() > placeOf(QStringLiteral("Addon 1")).y());
        QCOMPARE(placeOf(QStringLiteral("Addon 2")).x(), placeOf(QStringLiteral("Addon 1")).x());

        // The menu at the end of the card stays inside the window.
        const QQuickItem* more = findNamed(m_window->contentItem(), QStringLiteral("addonMenuButton"));
        QVERIFY(more != nullptr);
        QTRY_VERIFY(more->mapToScene(QPointF(more->width(), 0)).x() < width);
    }

    const double first = placeOf(QStringLiteral("Asked first when you play a song.")).y();
    QVERIFY(first < placeOf(QStringLiteral("Addon 2")).y());
    QVERIFY(first < placeOf(QStringLiteral("Asked when the ones above don't have a song.")).y());
}

void AddonsPageTest::aCardOffersWhatHelps()
{
    addAddon(1);
    QTRY_VERIFY(find(QStringLiteral("Plays the songs you find.")));
    QVERIFY(transport().answer(kManifest, FakeHttpTransport::failed(FailureKind::Network)));
    QTRY_VERIFY(find(QStringLiteral("Can't be reached")));

    transport().script(kMatch, keyAccepted());
    click(QStringLiteral("Try again"));
    QVERIFY(transport().answer(kManifest, manifest()));
    QTRY_VERIFY(find(QStringLiteral("Ready")));
    QVERIFY(!find(QStringLiteral("Try again")));
}

void AddonsPageTest::pausedSaysWhatBringsTheAddonsBack()
{
    addAddon(1);
    QTRY_VERIFY(find(QStringLiteral("Add addon")));
    QVERIFY(m_modes->modes.setMode(SourceMode::LocalOnly));
    QTRY_VERIFY(find(QStringLiteral("Paused while only this PC's music plays")));
    QVERIFY(find(QStringLiteral("Addons come back when you turn off This PC only.")));
    QVERIFY(find(QStringLiteral("Off")));
    // One can still be added, for when they come back.
    QVERIFY(find(QStringLiteral("Add addon")));
}

QTEST_MAIN(AddonsPageTest)
#include "tst_addons_page.moc"
