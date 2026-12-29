#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr char TitleQml[] = R"(
import QtQuick
import LastMusicPlayer
Window {
    property alias title: title
    property bool reduced: false

    width: 400
    height: 100
    visible: true
    LayoutMirroring.enabled: Direction.mirrored
    LayoutMirroring.childrenInherit: true
    onReducedChanged: Motion.reduced = reduced
    Component.onCompleted: Motion.reduced = false
    GlidingText {
        id: title

        // So that the test need not wait.
        restMs: 60
        glideMsPerPixel: 1
        width: 300
        font: Theme.fullScreenTitle
        lineHeight: Theme.lineHeightFullScreenTitle
        text: "Evening"
    }
}
)";

const QString LongTitle = QStringLiteral("A very quiet evening by the river, and the long way home");

} // namespace

// A title on one line, whatever its length.
class GlidingTextTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void aShortTitleRests();
    void aLongTitleGlidesToItsEndAndBack();
    void anotherTitleStartsAtItsStart();
    void reducedMotionCutsTheTitle();
    void aLongTitleStartsWithItsFirstLetter_data();
    void aLongTitleStartsWithItsFirstLetter();

private:
    [[nodiscard]] qreal progress() const { return m_title->property("progress").toReal(); }
    // The text itself, inside the layer that fades it.
    [[nodiscard]] QQuickItem* label() const { return m_title->childItems().constFirst()->childItems().constFirst(); }

    QQmlEngine m_engine;
    std::unique_ptr<QQuickWindow> m_window;
    QQuickItem* m_title = nullptr;
};

void GlidingTextTest::init()
{
    QQmlComponent component(&m_engine);
    component.setData(TitleQml, QUrl());
    m_window.reset(qobject_cast<QQuickWindow*>(component.create()));
    QVERIFY2(m_window, qPrintable(component.errorString()));
    m_title = m_window->property("title").value<QQuickItem*>();
    QVERIFY(m_title);
    QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
}

void GlidingTextTest::cleanup()
{
    m_window.reset();
}

void GlidingTextTest::aShortTitleRests()
{
    QVERIFY(!m_title->property("glides").toBool());
    QTest::qWait(150);
    QCOMPARE(progress(), 0.0);
    QCOMPARE(label()->x(), 0.0);
}

void GlidingTextTest::aLongTitleGlidesToItsEndAndBack()
{
    const qreal oneLine = m_title->height();
    m_title->setProperty("text", LongTitle);
    QVERIFY(m_title->property("glides").toBool());
    QCOMPARE(m_title->height(), oneLine);
    QCOMPARE(label()->x(), 0.0);

    QTRY_COMPARE(progress(), 1.0);
    QCOMPARE(label()->x() + label()->width(), m_title->width());
    QTRY_COMPARE(progress(), 0.0);
}

void GlidingTextTest::anotherTitleStartsAtItsStart()
{
    m_title->setProperty("text", LongTitle);
    QTRY_VERIFY(progress() > 0.2);
    m_title->setProperty("text", QStringLiteral("Morning"));
    QCOMPARE(progress(), 0.0);
    QVERIFY(!m_title->property("glides").toBool());
}

void GlidingTextTest::reducedMotionCutsTheTitle()
{
    m_window->setProperty("reduced", true);
    m_title->setProperty("text", LongTitle);
    QVERIFY(!m_title->property("glides").toBool());
    QCOMPARE(label()->width(), m_title->width());
    QVERIFY(label()->property("truncated").toBool());
}

void GlidingTextTest::aLongTitleStartsWithItsFirstLetter_data()
{
    QTest::addColumn<QString>("title");
    QTest::addColumn<Qt::LayoutDirection>("direction");
    QTest::addColumn<bool>("startsRight");
    // The test machine may have no Arabic font: Latin letters give it its width.
    const QString arabic = QStringLiteral("(\u0645\u0633\u0627\u0621) ") + LongTitle;
    QTest::newRow("Latin") << LongTitle << Qt::LeftToRight << false;
    QTest::newRow("Latin in a mirrored window") << LongTitle << Qt::RightToLeft << false;
    QTest::newRow("Arabic") << arabic << Qt::LeftToRight << true;
    QTest::newRow("Arabic in a mirrored window") << arabic << Qt::RightToLeft << true;
}

void GlidingTextTest::aLongTitleStartsWithItsFirstLetter()
{
    QFETCH(QString, title);
    QFETCH(Qt::LayoutDirection, direction);
    QFETCH(bool, startsRight);
    QGuiApplication::setLayoutDirection(direction);
    const auto restored = qScopeGuard([] { QGuiApplication::setLayoutDirection(Qt::LeftToRight); });
    const auto leftEnd = [this] { return label()->x(); };
    const auto rightEnd = [this] { return label()->x() + label()->width() - m_title->width(); };

    m_title->setProperty("text", title);
    QVERIFY(m_title->property("glides").toBool());
    QCOMPARE(startsRight ? rightEnd() : leftEnd(), 0.0);
    QTRY_COMPARE(progress(), 1.0);
    QCOMPARE(startsRight ? leftEnd() : rightEnd(), 0.0);
}

QTEST_MAIN(GlidingTextTest)
#include "tst_gliding_text.moc"
