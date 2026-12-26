#include <QByteArray>
#include <QGuiApplication>
#include <QList>
#include <QMetaObject>
#include <QQmlComponent>
#include <QQmlEngine>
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

        layOut(*rows, width);
        QTEST(static_cast<int>(firstRowOf(*rows).size()), "columns");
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
