#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QScopeGuard>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr char ShelfQml[] = R"(
import QtQuick
import LastMusicPlayer
Shelf {
    id: shelf

    LayoutMirroring.enabled: Direction.mirrored
    LayoutMirroring.childrenInherit: true

    model: 12
    delegate: Rectangle {
        width: shelf.cardWidth
        height: shelf.cardWidth
    }
}
)";

[[nodiscard]] QList<QQuickItem*> itemsNamed(QQuickItem* root, QByteArrayView className)
{
    QList<QQuickItem*> found;
    for (QQuickItem* child : root->childItems()) {
        if (QByteArrayView(child->metaObject()->className()).startsWith(className)) {
            found.append(child);
        }
        found.append(itemsNamed(child, className));
    }
    return found;
}

} // namespace

// A row of cards never shows part of one: whole cards share its width, and an
// arrow moves it by whole cards.
class ShelfTest : public QObject {
    Q_OBJECT

private slots:
    void wholeCardsShareTheWidth_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<int>("cardsInView");
        QTest::newRow("narrow") << 300 << 2;
        QTest::newRow("just too narrow for four") << 746 << 3;
        QTest::newRow("four at the least width") << 747 << 4;
        QTest::newRow("wide") << 1262 << 6;
    }

    void wholeCardsShareTheWidth()
    {
        QFETCH(int, width);
        QFETCH(int, cardsInView);
        const std::unique_ptr<QQuickItem> shelf = makeShelf(width);
        QVERIFY(shelf);

        const qreal cardWidth = shelf->property("cardWidth").toReal();
        const qreal spacing = shelf->property("cardSpacing").toReal();
        QCOMPARE(shelf->property("cardsInView").toInt(), cardsInView);
        QCOMPARE(cardsInView * cardWidth + (cardsInView - 1) * spacing, qreal(width));
    }

    void anArrowMovesByWholeCards_data()
    {
        QTest::addColumn<Qt::LayoutDirection>("direction");
        QTest::newRow("left to right") << Qt::LeftToRight;
        QTest::newRow("right to left") << Qt::RightToLeft;
    }

    void anArrowMovesByWholeCards()
    {
        QFETCH(Qt::LayoutDirection, direction);
        QGuiApplication::setLayoutDirection(direction);
        const auto restored = qScopeGuard([] { QGuiApplication::setLayoutDirection(Qt::LeftToRight); });
        const std::unique_ptr<QQuickItem> shelf = makeShelf(747);
        QVERIFY(shelf);
        const QList<QQuickItem*> rows = itemsNamed(shelf.get(), "QQuickListView");
        const QList<QQuickItem*> arrows = itemsNamed(shelf.get(), "ShelfArrow");
        QCOMPARE(rows.size(), 1);
        QCOMPARE(arrows.size(), 2);
        QQuickItem* row = rows.constFirst();
        QVERIFY(QMetaObject::invokeMethod(row, "forceLayout"));
        const qreal start = row->property("contentX").toReal();
        const qreal step = shelf->property("cardWidth").toReal() + shelf->property("cardSpacing").toReal();
        const qreal ahead = direction == Qt::RightToLeft ? -step : step;
        const auto cardsPassed = [row, start, ahead] { return (row->property("contentX").toReal() - start) / ahead; };

        // From between two cards the row stops at a whole one.
        row->setProperty("contentX", start + 0.3 * ahead);
        QVERIFY(QMetaObject::invokeMethod(arrows.at(1), "clicked"));
        QTRY_COMPARE(cardsPassed(), 4.0);
        QVERIFY(QMetaObject::invokeMethod(arrows.at(1), "clicked"));
        QTRY_COMPARE(cardsPassed(), 8.0);
        // The last four of the twelve are in view: there is no further.
        QVERIFY(QMetaObject::invokeMethod(arrows.at(1), "clicked"));
        QTest::qWait(50);
        QTRY_COMPARE(cardsPassed(), 8.0);
        QVERIFY(QMetaObject::invokeMethod(arrows.at(0), "clicked"));
        QTRY_COMPARE(cardsPassed(), 4.0);
    }

private:
    std::unique_ptr<QQuickItem> makeShelf(int width)
    {
        QQmlComponent component(&m_engine);
        component.setData(ShelfQml, QUrl());
        std::unique_ptr<QObject> object(component.createWithInitialProperties({{QStringLiteral("width"), width}}));
        if (object == nullptr) {
            qWarning("%s", qPrintable(component.errorString()));
        }
        return std::unique_ptr<QQuickItem>(qobject_cast<QQuickItem*>(object.release()));
    }

    QQmlEngine m_engine;
};

QTEST_MAIN(ShelfTest)
#include "tst_shelf.moc"
