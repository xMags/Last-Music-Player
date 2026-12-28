#include <QGuiApplication>
#include <QMetaObject>
#include <QMouseEvent>
#include <QPointF>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr char FieldQml[] = R"(
import QtQuick
import LastMusicPlayer
SearchField {
    width: 400
    height: 44
}
)";

// A press and release over the window, as a click would send.
void click(QQuickWindow& window, QPointF at)
{
    const QPointF global = window.mapToGlobal(at);
    QMouseEvent press(QEvent::MouseButtonPress, at, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QGuiApplication::sendEvent(&window, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, at, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QGuiApplication::sendEvent(&window, &release);
}

} // namespace

// The search box: with clickOpens a click over the text reports `clicked`
// (Home's box opens Browse with it); without, the click is the field's own.
class SearchFieldTest : public QObject {
    Q_OBJECT

private slots:
    void clickOverTheTextReportsAClickOnlyWhenAsked_data()
    {
        QTest::addColumn<bool>("clickOpens");
        QTest::addColumn<int>("clicks");
        QTest::newRow("clickOpens") << true << 1;
        QTest::newRow("plain field") << false << 0;
    }

    void clickOverTheTextReportsAClickOnlyWhenAsked()
    {
        QFETCH(bool, clickOpens);
        QFETCH(int, clicks);

        QQmlEngine engine;
        QQuickWindow window; // never shown
        window.resize(400, 44);
        QQmlComponent component(&engine);
        component.setData(FieldQml, QUrl());
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));
        auto* field = qobject_cast<QQuickItem*>(object.get());
        QVERIFY(field);
        field->setParentItem(window.contentItem());
        field->setProperty("clickOpens", clickOpens);
        QSignalSpy clicked(field, SIGNAL(clicked()));

        // Over the text, where the field's TextInput lies.
        click(window, QPointF(120, 22));

        QCOMPARE(clicked.count(), clicks);
    }

    // The page's query fills the box, but its own answer to the typing never
    // takes back a letter or a space typed since.
    void thePagesQueryNeverUndoesTheTyping()
    {
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(FieldQml, QUrl());
        std::unique_ptr<QObject> field(component.createWithInitialProperties({{QStringLiteral("query"), "sitar"}}));
        QVERIFY2(field, qPrintable(component.errorString()));
        QCOMPARE(field->property("text").toString(), QStringLiteral("sitar"));

        field->setProperty("text", QStringLiteral("radio "));
        field->setProperty("query", QStringLiteral("radio"));
        QCOMPARE(field->property("text").toString(), QStringLiteral("radio "));

        field->setProperty("query", QString());
        QCOMPARE(field->property("text").toString(), QString());
    }

    // With text in the box an × shows; pressing it empties the box and
    // reports the empty query, so the page drops its results. (The window is
    // never shown, so the box's row is not laid out: the × is pressed through
    // the button itself rather than at a spot in the window.)
    void theClearButtonEmptiesTheBoxAndSaysSo()
    {
        QQmlEngine engine;
        QQuickWindow window; // never shown
        window.resize(400, 44);
        QQmlComponent component(&engine);
        component.setData(FieldQml, QUrl());
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));
        auto* field = qobject_cast<QQuickItem*>(object.get());
        QVERIFY(field);
        field->setParentItem(window.contentItem());
        auto* clearButton = field->findChild<QQuickItem*>(QStringLiteral("clearButton"));
        QVERIFY(clearButton);
        QVERIFY(!clearButton->isVisible());
        field->setProperty("text", QStringLiteral("bollywood"));
        QVERIFY(clearButton->isVisible());
        QSignalSpy edited(field, SIGNAL(queryEdited(QString)));
        QSignalSpy committed(field, SIGNAL(queryCommitted(QString)));

        QVERIFY(QMetaObject::invokeMethod(clearButton, "click"));

        QCOMPARE(field->property("text").toString(), QString());
        QVERIFY(!clearButton->isVisible());
        QCOMPARE(edited.count(), 1);
        QCOMPARE(edited.constFirst().constFirst().toString(), QString());
        QCOMPARE(committed.count(), 1);
        QCOMPARE(committed.constFirst().constFirst().toString(), QString());
    }
};

QTEST_MAIN(SearchFieldTest)
#include "tst_search_field.moc"
