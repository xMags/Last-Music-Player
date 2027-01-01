#include <QColor>
#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "../core/PlayerFixture.h"
#include "ui/motion/MotionEffects.h"
#include "ui/player/FullscreenPlayerViewModel.h"
#include "ui/shell/AppRoot.h"
#include "ui/shell/ShellLayoutViewModel.h"
#include "ui/theme/Theme.h"
#include "ui/toasts/ToastQueue.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr char DialogsQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    id: window
    width: 900
    height: 700
    visible: true
    Item { objectName: "page" }
    Item { objectName: "player" }
    property ConfirmDialog question: ConfirmDialog {
        parent: window.contentItem
        title: "Add a playback source"
        description: "Melometa finds music but doesn't play it. Choose where your songs should play from."
        choices: ["Add a playback addon", "Sign in", "Use an API key"]
    }
    property ConfirmDialog removal: ConfirmDialog {
        parent: window.contentItem
        title: "Delete playlist?"
        confirmLabel: "Delete"
        danger: true
    }
    property TextPromptDialog prompt: TextPromptDialog {
        parent: window.contentItem
        title: "New playlist"
        fieldLabel: "Name"
        submitLabel: "Create"
    }
}
)";

QQuickItem* findText(QQuickItem* root, const QString& text)
{
    if (root->isVisible() && root->property("text").toString() == text) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = findText(child, text)) {
            return found;
        }
    }
    return nullptr;
}

// The blurred picture of what lies behind a dialog.
QQuickItem* findBlur(QQuickItem* root)
{
    if (root->property("blurPx").isValid()) {
        return root;
    }
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* found = findBlur(child)) {
            return found;
        }
    }
    return nullptr;
}

QPoint centreOf(const QQuickItem* item)
{
    return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
}

} // namespace

// The app's dialogs: a question with several answers, and a prompt.
class DialogsTest : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        m_fixture = std::make_unique<PlayerFixture>();
        QVERIFY(m_fixture->ok());
        m_player = m_fixture->makeController();
        m_fullscreen = std::make_unique<lmp::ui::FullscreenPlayerViewModel>(*m_player, m_fixture->settings, m_layout,
                                                                            m_toasts);
        m_app = std::make_unique<lmp::ui::AppRoot>(
            lmp::ui::AppRoot::Parts{.fullscreen = m_fullscreen.get(), .effects = &m_effects});
        lmp::ui::AppRoot::registerInstance(m_app.get());
        m_engine = std::make_unique<QQmlEngine>();
        QQmlComponent component(m_engine.get());
        component.setData(DialogsQml, QUrl());
        m_window.reset(qobject_cast<QQuickWindow*>(component.create()));
        QVERIFY2(m_window, qPrintable(component.errorString()));
        QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
    }

    void cleanup()
    {
        m_window.reset();
        m_engine.reset();
        m_app.reset();
        m_fullscreen.reset();
        m_player.reset();
        m_fixture.reset();
    }

    void theScreenInUseShowsBehindADialog()
    {
        m_effects.setWindowBackdrop(m_window->findChild<QQuickItem*>(QStringLiteral("page")));
        m_effects.setFullscreenPlayer(m_window->findChild<QQuickItem*>(QStringLiteral("player")));
        QObject* removal = m_window->property("removal").value<QObject*>();
        QVERIFY(QMetaObject::invokeMethod(removal, "open"));
        QTRY_VERIFY(removal->property("opened").toBool());
        const QQuickItem* blur = findBlur(m_window->contentItem());
        QVERIFY(blur);
        QCOMPARE(blur->property("source").value<QQuickItem*>(), m_effects.windowBackdrop());

        const QList<lmp::core::Track> songs = m_fixture->songs({QStringLiteral("a")});
        m_player->playInContext(songs.first(), songs);
        settle();
        m_fullscreen->openPlayer();
        QVERIFY(m_fullscreen->isOpen());
        QCOMPARE(blur->property("source").value<QQuickItem*>(), m_effects.fullscreenPlayer());
    }

    void aQuestionReportsTheAnswerChosen()
    {
        QObject* question = m_window->property("question").value<QObject*>();
        QSignalSpy chosen(question, SIGNAL(choiceMade(int)));
        QVERIFY(QMetaObject::invokeMethod(question, "open"));
        QTRY_VERIFY(question->property("opened").toBool());

        QQuickItem* signIn = findText(m_window->contentItem(), QStringLiteral("Sign in"));
        QVERIFY(signIn);
        QVERIFY(!findText(m_window->contentItem(), QStringLiteral("OK")));
        QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, centreOf(signIn));
        QCOMPARE(chosen.count(), 1);
        QCOMPARE(chosen.first().first().toInt(), 1);
        QTRY_VERIFY(!question->property("visible").toBool());
    }

    void aRemovalAsksWithADangerButton()
    {
        QObject* removal = m_window->property("removal").value<QObject*>();
        QSignalSpy confirmed(removal, SIGNAL(confirmed()));
        QVERIFY(QMetaObject::invokeMethod(removal, "open"));
        QTRY_VERIFY(removal->property("opened").toBool());

        QQuickItem* cancel = findText(m_window->contentItem(), QStringLiteral("Cancel"));
        QVERIFY(cancel);
        QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, centreOf(cancel));
        QTRY_VERIFY(!removal->property("visible").toBool());
        QCOMPARE(confirmed.count(), 0);

        QVERIFY(QMetaObject::invokeMethod(removal, "open"));
        QTRY_VERIFY(removal->property("opened").toBool());
        QQuickItem* remove = findText(m_window->contentItem(), QStringLiteral("Delete"));
        QVERIFY(remove);
        QCOMPARE(remove->property("fill").value<QColor>(), m_theme.danger());
        QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, centreOf(remove));
        QCOMPARE(confirmed.count(), 1);
    }

    void aBusyPromptStaysOpen()
    {
        QObject* prompt = m_window->property("prompt").value<QObject*>();
        QVERIFY(QMetaObject::invokeMethod(prompt, "open"));
        QTRY_VERIFY(prompt->property("opened").toBool());
        QVERIFY(prompt->setProperty("busy", true));

        QTest::keyClick(m_window.get(), Qt::Key_Escape);
        QVERIFY(prompt->property("opened").toBool());
        QVERIFY(prompt->setProperty("busy", false));
        QTest::keyClick(m_window.get(), Qt::Key_Escape);
        QTRY_VERIFY(!prompt->property("visible").toBool());
    }

    void aPromptSubmitsWithEnter()
    {
        QObject* prompt = m_window->property("prompt").value<QObject*>();
        QSignalSpy submitted(prompt, SIGNAL(submitted(QString)));
        QVERIFY(QMetaObject::invokeMethod(prompt, "open"));
        QTRY_VERIFY(prompt->property("opened").toBool());

        QTest::keyClick(m_window.get(), 'a');
        QTest::keyClick(m_window.get(), Qt::Key_Return);
        QCOMPARE(submitted.count(), 1);
        QCOMPARE(submitted.first().first().toString(), QStringLiteral("a"));
    }

private:
    const lmp::ui::Theme m_theme;
    lmp::ui::MotionEffects m_effects;
    lmp::ui::ShellLayoutViewModel m_layout;
    lmp::ui::ToastQueue m_toasts;
    std::unique_ptr<PlayerFixture> m_fixture;
    std::unique_ptr<lmp::core::PlayerController> m_player;
    std::unique_ptr<lmp::ui::FullscreenPlayerViewModel> m_fullscreen;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
};

QTEST_MAIN(DialogsTest)
#include "tst_dialogs.moc"
