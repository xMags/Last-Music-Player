#include <QByteArray>
#include <QGuiApplication>
#include <QList>
#include <QMetaObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlProperty>
#include <QQuickItem>
#include <QTest>
#include <QUrl>
#include <QtQml/qqmlextensionplugin.h>

#include <cmath>
#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr char CardRowsQml[] = R"(
import QtQuick
import LastMusicPlayer

CardRows {
    id: rows

    model: 40

    delegate: Item {
        objectName: "card"
        width: rows.cardWidth
        height: 100
    }
}
)";

QList<QQuickItem*> firstRowOf(const QQuickItem& rows)
{
    QList<QQuickItem*> cards;
    for (QQuickItem* item : rows.childItems()) {
        if (item->objectName() == QLatin1StringView("card") && item->y() == 0) {
            cards.append(item);
        }
    }
    return cards;
}

} // namespace

// How CardRows shares its width among its cards.
class CardRowsTest : public QObject {
    Q_OBJECT

private slots:
    void fitsAsManyColumnsAsTheWidthHolds_data()
    {
        QTest::addColumn<qreal>("width");
        QTest::addColumn<int>("columns");
        QTest::newRow("narrower than a card") << 120.0 << 1;
        QTest::newRow("just under two") << 339.0 << 1;
        QTest::newRow("exactly two") << 340.0 << 2;
        QTest::newRow("four and a part") << 784.0 << 4;
        QTest::newRow("exactly five") << 880.0 << 5;
    }

    void fitsAsManyColumnsAsTheWidthHolds()
    {
        QFETCH(qreal, width);
        QQmlEngine engine;
        const std::unique_ptr<QQuickItem> rows = createRows(engine);
        QVERIFY(rows);
        QVERIFY(QQmlProperty::write(rows.get(), QStringLiteral("minimumCardWidth"), 160));

        layOut(*rows, width);
        QTEST(static_cast<int>(firstRowOf(*rows).size()), "columns");
    }

    void loadsOnlyNearbyRowsAsThePageScrollsAndResizes()
    {
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(R"(
import QtQuick
import LastMusicPlayer

Flickable {
    id: viewport

    width: 340
    height: 100
    contentHeight: cards.y + cards.height

    CardRows {
        id: cards

        objectName: "cards"
        y: 200
        width: viewport.width
        model: 20

        InViewWatch {
            id: window
            target: cards
            margin: 20
        }

        delegate: Loader {
            required property int index

            objectName: "card" + index
            width: cards.cardWidth
            height: 100
            active: window.overlaps(y, height)
            sourceComponent: Item {}
        }
    }
}
)", QUrl());
        const std::unique_ptr<QQuickItem> page(qobject_cast<QQuickItem*>(component.create()));
        QVERIFY2(page, qPrintable(component.errorString()));
        QQuickItem* cards = page->findChild<QQuickItem*>(QStringLiteral("cards"));
        QVERIFY(cards);
        QMetaObject::invokeMethod(cards, "forceLayout");
        const auto loaded = [cards](int index) {
            const QString name = QStringLiteral("card%1").arg(index);
            for (const QQuickItem* card : cards->childItems()) {
                if (card->objectName() == name) {
                    return !card->childItems().isEmpty();
                }
            }
            return false;
        };

        QCOMPARE(cards->property("columns").toInt(), 2);
        QVERIFY(!loaded(0));
        page->setProperty("contentY", 200);
        QTRY_VERIFY(loaded(0) && loaded(1) && !loaded(2));
        page->setProperty("contentY", 320);
        QTRY_VERIFY(!loaded(0) && loaded(2) && loaded(3) && !loaded(4));
        page->setWidth(520);
        QMetaObject::invokeMethod(cards, "forceLayout");
        QCOMPARE(cards->property("columns").toInt(), 3);
        QTRY_VERIFY(!loaded(2) && loaded(3) && loaded(5) && !loaded(6));
        page->setProperty("contentY", 0);
        QTRY_VERIFY(!loaded(3));
    }

    // The card widths rarely divide evenly, and a rounded-up sum must not
    // push the last card of a row to the next one.
    void fillsTheRowAtEveryWidth()
    {
        constexpr int narrowest = 340;
        constexpr int widest = 2600;
        QQmlEngine engine;
        const std::unique_ptr<QQuickItem> rows = createRows(engine);
        QVERIFY(rows);

        for (int width = narrowest; width <= widest; ++width) {
            layOut(*rows, width);
            const QList<QQuickItem*> cards = firstRowOf(*rows);
            QCOMPARE(cards.size(), rows->property("columns").toInt());
            const qreal end = cards.last()->x() + cards.last()->width();
            QVERIFY2(std::abs(end - width) < 0.5, qPrintable(QStringLiteral("%1 of %2").arg(end).arg(width)));
        }
    }

private:
    static std::unique_ptr<QQuickItem> createRows(QQmlEngine& engine)
    {
        QQmlComponent component(&engine);
        component.setData(CardRowsQml, QUrl());
        std::unique_ptr<QQuickItem> rows(qobject_cast<QQuickItem*>(component.create()));
        if (!rows) {
            qWarning("%s", qPrintable(component.errorString()));
        }
        return rows;
    }

    static void layOut(QQuickItem& rows, qreal width)
    {
        rows.setWidth(width);
        QMetaObject::invokeMethod(&rows, "forceLayout");
    }
};

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
    QGuiApplication app(argc, argv);
    CardRowsTest test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}
#include "tst_card_rows.moc"
