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

#include "ui/motion/MotionEffects.h"
#include "ui/shell/AppRoot.h"
#include "ui/theme/Theme.h"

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
    color: "red"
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
        m_app = std::make_unique<lmp::ui::AppRoot>(lmp::ui::AppRoot::Parts{.effects = &m_effects});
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

    void theAppStaysInSightBehindADialog()
    {
        QObject* question = m_window->property("question").value<QObject*>();
        QVERIFY(QMetaObject::invokeMethod(question, "open"));
        QTRY_VERIFY(question->property("opened").toBool());

        const auto besideTheCard = [this]() { return m_window->grabWindow().pixelColor(30, 30); };
        QTRY_VERIFY(besideTheCard().red() < 255); // dimmed
        QVERIFY(besideTheCard().red() > 50);
        QVERIFY(besideTheCard().red() > 3 * besideTheCard().green());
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
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
};

QTEST_MAIN(DialogsTest)
#include "tst_dialogs.moc"
