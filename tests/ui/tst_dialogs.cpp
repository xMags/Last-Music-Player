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
    property ConfirmDialog question: ConfirmDialog {
        parent: window.contentItem
        title: "Add a playback source"
        description: "Melometa finds music but doesn't play it. Choose where your songs should play from."
        choices: ["Add a playback addon", "Sign in", "Use an API key"]
    }
    property TextPromptDialog prompt: TextPromptDialog {
        parent: window.contentItem
        title: "Add a playback addon"
        description: "Songs you find play through it. Only add an addon you run yourself or trust."
        fieldLabel: "Address"
        secretLabel: "Key"
        submitLabel: "Add"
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

// The app's dialogs: a question with several answers, and a prompt that also
// asks for a secret.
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

    void aPromptHidesItsSecretAndSubmitsFromIt()
    {
        QObject* prompt = m_window->property("prompt").value<QObject*>();
        QSignalSpy submitted(prompt, SIGNAL(submitted(QString)));
        QVERIFY(QMetaObject::invokeMethod(prompt, "open"));
        QTRY_VERIFY(prompt->property("opened").toBool());

        // Enter goes from the first field to the secret, and from there submits.
        QTest::keyClick(m_window.get(), 'a');
        QTest::keyClick(m_window.get(), Qt::Key_Return);
        QCOMPARE(submitted.count(), 0);
        QTest::keyClick(m_window.get(), 'b');
        QCOMPARE(prompt->property("secret").toString(), QStringLiteral("b"));
        QTest::keyClick(m_window.get(), Qt::Key_Return);
        QCOMPARE(submitted.count(), 1);
        QCOMPARE(submitted.first().first().toString(), QStringLiteral("a"));
    }

private:
    lmp::ui::MotionEffects m_effects;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
};

QTEST_MAIN(DialogsTest)
#include "tst_dialogs.moc"
