#include <QByteArray>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QTest>
#include <QUrl>
#include <QtQml/qqmlextensionplugin.h>

#include <algorithm>
#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

// How many tiles of a list a TileGrid shows.
class TileGridTest : public QObject {
    Q_OBJECT

private slots:
    void showsWholeRowsUpToItsLimit_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<int>("tiles");
        QTest::addColumn<int>("rowLimit");
        QTest::addColumn<int>("shown");
        QTest::addColumn<bool>("hasMore");
        QTest::newRow("more than two wide rows") << 1000 << 11 << 2 << 8 << true;
        QTest::newRow("more than two narrow rows") << 500 << 11 << 2 << 4 << true;
        QTest::newRow("exactly two rows") << 1000 << 8 << 2 << 8 << false;
        QTest::newRow("less than two rows") << 1000 << 6 << 2 << 6 << false;
        QTest::newRow("more than one wide row") << 1000 << 6 << 1 << 4 << true;
        QTest::newRow("no limit") << 1000 << 30 << 0 << 30 << false;
        QTest::newRow("nothing") << 1000 << 0 << 2 << 0 << false;
    }

    void showsWholeRowsUpToItsLimit()
    {
        QFETCH(int, width);
        QFETCH(int, tiles);
        QFETCH(int, rowLimit);
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(QStringLiteral(R"(
import QtQuick
import LastMusicPlayer

TileGrid {
    id: grid

    width: %1
    model: %2
    rowLimit: %3

    delegate: Item {
        required property int index

        objectName: "tile"
        visible: grid.shows(index)
        width: grid.tileWidth
        height: 100
    }
}
)").arg(width).arg(tiles).arg(rowLimit).toUtf8(), QUrl());
        const std::unique_ptr<QObject> created(component.create());
        QVERIFY2(created, qPrintable(component.errorString()));
        const QQuickItem* grid = qobject_cast<QQuickItem*>(created.get());
        QVERIFY(grid != nullptr);

        const QList<QQuickItem*> items = grid->childItems();
        const auto shown = std::count_if(items.begin(), items.end(), [](const QQuickItem* item) {
            return item->objectName() == QLatin1StringView("tile") && item->isVisible();
        });
        QTEST(static_cast<int>(shown), "shown");
        QTEST(grid->property("hasMore").toBool(), "hasMore");
    }
};

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
    QGuiApplication app(argc, argv);
    TileGridTest test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}
#include "tst_tile_grid.moc"
