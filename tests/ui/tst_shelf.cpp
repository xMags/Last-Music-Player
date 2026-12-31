#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QScopeGuard>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <algorithm>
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

// Too few cards to fill the row.
constexpr char ShortShelfQml[] = R"(
import QtQuick
import LastMusicPlayer
Shelf {
    id: shelf

    LayoutMirroring.enabled: Direction.mirrored
    LayoutMirroring.childrenInherit: true

    model: 2
    delegate: Rectangle {
        required property int index
        objectName: "card" + index
        width: shelf.cardWidth
        height: shelf.cardWidth
    }
}
)";

// As above, between a first card as wide as two and a last one.
constexpr char LeadShelfQml[] = R"(
import QtQuick
import LastMusicPlayer
Shelf {
    id: shelf

    LayoutMirroring.enabled: Direction.mirrored
    LayoutMirroring.childrenInherit: true

    model: 6
    leadCards: 2
    leadCard: Rectangle { objectName: "lead" }
    lastCard: Rectangle { objectName: "last" }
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
        QTest::newRow("a small window") << 747 << 4;
        QTest::newRow("a medium window") << 990 << 5;
        QTest::newRow("a large window") << 1130 << 5;
        QTest::newRow("a whole screen") << 1678 << 6;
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
        const std::unique_ptr<QQuickItem> shelf = makeShelf(748);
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

    void restsOnWholeCards_data()
    {
        anArrowMovesByWholeCards_data();
    }

    void restsOnWholeCards()
    {
        QFETCH(Qt::LayoutDirection, direction);
        QGuiApplication::setLayoutDirection(direction);
        const auto restored = qScopeGuard([] { QGuiApplication::setLayoutDirection(Qt::LeftToRight); });
        const std::unique_ptr<QQuickItem> shelf = makeShelf(747);
        QVERIFY(shelf);
        QQuickItem* row = itemsNamed(shelf.get(), "QQuickListView").constFirst();
        QVERIFY(QMetaObject::invokeMethod(row, "forceLayout"));
        const qreal sign = direction == Qt::RightToLeft ? -1 : 1;
        const auto step = [&shelf] {
            return shelf->property("cardWidth").toReal() + shelf->property("cardSpacing").toReal();
        };
        // The start edge of the first card, or its right edge when mirrored.
        const auto start = [row, direction] {
            const qreal origin = row->property("originX").toReal();
            return direction == Qt::RightToLeft
                ? origin + row->property("contentWidth").toReal() + row->property("rightMargin").toReal() - row->width()
                : origin - row->property("leftMargin").toReal();
        };
        const auto cardsPassed = [&] { return (row->property("contentX").toReal() - start()) * sign / step(); };

        // Let go between two cards.
        row->setProperty("contentX", start() + 2.7 * sign * step());
        QVERIFY(QMetaObject::invokeMethod(row, "movementEnded"));
        QTRY_VERIFY(qAbs(cardsPassed() - 3.0) < 0.01);

        // The same card leads at another width.
        shelf->setWidth(1000);
        QCOMPARE(shelf->property("cardsInView").toInt(), 5);
        QTRY_VERIFY(qAbs(cardsPassed() - 3.0) < 0.01);
    }

    void aShortRowStartsAtTheReadingSide_data()
    {
        anArrowMovesByWholeCards_data();
    }

    void aShortRowStartsAtTheReadingSide()
    {
        QFETCH(Qt::LayoutDirection, direction);
        QGuiApplication::setLayoutDirection(direction);
        const auto restored = qScopeGuard([] { QGuiApplication::setLayoutDirection(Qt::LeftToRight); });
        const std::unique_ptr<QQuickItem> shelf = makeShelf(747, ShortShelfQml);
        QVERIFY(shelf);
        QQuickItem* row = itemsNamed(shelf.get(), "QQuickListView").constFirst();
        QVERIFY(QMetaObject::invokeMethod(row, "forceLayout"));
        const QList<QQuickItem*> cards = itemsNamed(row, "QQuickRectangle");
        QCOMPARE(cards.size(), 2);
        // How far the nearest card stands from the side one reads from.
        const auto gap = [&] {
            qreal nearest = shelf->width();
            for (const QQuickItem* card : cards) {
                const qreal left = card->mapToItem(shelf.get(), QPointF()).x();
                const qreal fromStart = direction == Qt::RightToLeft ? shelf->width() - left - card->width() : left;
                nearest = std::min(nearest, fromStart);
            }
            return nearest;
        };
        QTRY_VERIFY(qAbs(gap()) < 0.01);

        shelf->setWidth(1000);
        QTRY_VERIFY(qAbs(gap()) < 0.01);
    }

    void theLeadCardIsNeverCut_data()
    {
        anArrowMovesByWholeCards_data();
    }

    void theLeadCardIsNeverCut()
    {
        QFETCH(Qt::LayoutDirection, direction);
        QGuiApplication::setLayoutDirection(direction);
        const auto restored = qScopeGuard([] { QGuiApplication::setLayoutDirection(Qt::LeftToRight); });
        // Four cards in view: the lead takes two of them.
        const std::unique_ptr<QQuickItem> shelf = makeShelf(747, LeadShelfQml);
        QVERIFY(shelf);
        QQuickItem* row = itemsNamed(shelf.get(), "QQuickListView").constFirst();
        const QList<QQuickItem*> arrows = itemsNamed(shelf.get(), "ShelfArrow");
        QVERIFY(QMetaObject::invokeMethod(row, "forceLayout"));
        const auto* lead = shelf->findChild<QQuickItem*>(QStringLiteral("lead"));
        const auto* last = shelf->findChild<QQuickItem*>(QStringLiteral("last"));
        QVERIFY(lead != nullptr && last != nullptr);
        const qreal cardWidth = shelf->property("cardWidth").toReal();
        const qreal step = cardWidth + shelf->property("cardSpacing").toReal();
        const qreal sign = direction == Qt::RightToLeft ? -1 : 1;
        // How far a card stands from the row's start, in whole cards.
        const auto placeOf = [&](const QQuickItem* card) {
            const qreal left = card->mapToItem(shelf.get(), QPointF()).x();
            return (sign > 0 ? left : shelf->width() - left - card->width()) / step;
        };
        const auto isAt = [&](const QQuickItem* card, qreal place) { return qAbs(placeOf(card) - place) < 0.01; };

        QCOMPARE(lead->width(), cardWidth + step);
        QCOMPARE(last->width(), cardWidth);
        QTRY_VERIFY(isAt(lead, 0));

        // Let go with the lead cut in half: it leaves as a whole.
        row->setProperty("contentX", row->property("contentX").toReal() + 1.1 * sign * step);
        QVERIFY(QMetaObject::invokeMethod(row, "movementEnded"));
        QTRY_VERIFY(isAt(lead, -2));

        // The last card closes the row.
        QVERIFY(QMetaObject::invokeMethod(arrows.at(1), "clicked"));
        QTRY_VERIFY(isAt(last, 3));

        QVERIFY(QMetaObject::invokeMethod(arrows.at(0), "clicked"));
        QTest::qWait(500);
        QVERIFY(QMetaObject::invokeMethod(arrows.at(0), "clicked"));
        QTRY_VERIFY(isAt(lead, 0));

        // At another width it still leads.
        shelf->setWidth(1000);
        QTRY_VERIFY(isAt(lead, 0));
    }

private:
    std::unique_ptr<QQuickItem> makeShelf(int width, const char* qml = ShelfQml)
    {
        QQmlComponent component(&m_engine);
        component.setData(qml, QUrl());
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
