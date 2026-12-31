#include <QByteArray>
#include <QCoreApplication>
#include <QMouseEvent>
#include <QPointF>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <algorithm>
#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

// The largest zoom of any item in the card, and how strongly its light shows.
// An icon scales its own drawing to size, which is not a zoom.
[[nodiscard]] qreal zoomIn(const QQuickItem& item)
{
    if (QByteArray(item.metaObject()->className()).startsWith("Icon"))
        return 1;
    qreal zoom = item.scale();
    for (const QQuickItem* child : item.childItems())
        zoom = std::max(zoom, zoomIn(*child));
    return zoom;
}

// How far the card's picture has risen.
[[nodiscard]] qreal riseIn(const QQuickItem& item)
{
    if (QByteArray(item.metaObject()->className()).startsWith("CardFrame"))
        return item.y() - item.mapToItem(item.parentItem(), QPointF()).y();
    qreal rise = 0;
    for (const QQuickItem* child : item.childItems())
        rise = std::max(rise, riseIn(*child));
    return rise;
}

[[nodiscard]] qreal lightIn(const QQuickItem& item)
{
    qreal light = QByteArray(item.metaObject()->className()).startsWith("CardSheen") ? item.opacity() : 0;
    for (const QQuickItem* child : item.childItems())
        light = std::max(light, lightIn(*child));
    return light;
}

} // namespace

// The reaction every card shares (CardFrame): under the pointer the picture
// rises, zooms and a light shows on it, and all go when the pointer leaves.
class CardHoverTest : public QObject {
    Q_OBJECT

private slots:
    void cardAnswersThePointer_data()
    {
        QTest::addColumn<QString>("card");
        QTest::addColumn<bool>("reduced");
        QTest::addColumn<bool>("zooms");
        QTest::addColumn<bool>("lights");
        const QString card = QStringLiteral("T.AbstractButton { id: b; enabled: %2; width: 184; height: 184; hoverEnabled: true; HoverHandler { id: p }\n"
                                             "CardFrame { anchors.fill: parent; hovered: b.hovered; pointerAt: p.point.position; %1\n"
                                             "Rectangle { anchors.fill: parent; radius: 16; color: '#305080' } } }");
        const QString frame = card.arg(QStringLiteral("%1"), QStringLiteral("true"));
        QTest::newRow("empty mix") << card.arg(QString(), QStringLiteral("false")) << false << false << false;
        QTest::newRow("cover") << frame.arg(QString()) << false << true << true;
        QTest::newRow("round cover") << frame.arg(QStringLiteral("radius: width / 2")) << false << true << true;
        QTest::newRow("reduced motion") << frame.arg(QString()) << true << false << true;
    }

    void cardAnswersThePointer()
    {
        QFETCH(QString, card);
        QFETCH(bool, reduced);
        QFETCH(bool, zooms);
        QFETCH(bool, lights);
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(QStringLiteral("import QtQuick\nimport QtQuick.Templates as T\nimport LastMusicPlayer\n"
                                         "Rectangle { width: 260; height: 260; Component.onCompleted: Motion.reduced = %1\n%2 }")
                              .arg(reduced ? QStringLiteral("true") : QStringLiteral("false"), card)
                              .toUtf8(),
                          QUrl());
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));
        auto* scene = qobject_cast<QQuickItem*>(object.get());
        QVERIFY(scene);
        QQuickWindow window;
        window.resize(260, 260);
        scene->setParentItem(window.contentItem());
        QCOMPARE(zoomIn(*scene), 1.0);
        QCOMPARE(lightIn(*scene), 0.0);

        // Sent to this window only; the user's own pointer stays put.
        const auto movePointer = [&window](QPointF to) {
            QMouseEvent move(QEvent::MouseMove, to, to, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(&window, &move);
        };
        movePointer(QPointF(60, 70));
        QTest::qWait(600);
        QCOMPARE(zoomIn(*scene), zooms ? 1.045 : 1.0);
        QCOMPARE(riseIn(*scene), zooms ? 4.0 : 0.0);
        QCOMPARE(lightIn(*scene), lights ? 1.0 : 0.0);

        movePointer(QPointF(250, 250));
        QTRY_COMPARE(zoomIn(*scene), 1.0);
        QTRY_COMPARE(riseIn(*scene), 0.0);
        QTRY_COMPARE(lightIn(*scene), 0.0);
    }
};

QTEST_MAIN(CardHoverTest)
#include "tst_card_hover.moc"
