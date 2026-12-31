#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

// Three sections, each a little taller than the visible part of the page.
constexpr char PageQml[] = R"(
import QtQuick
import LastMusicPlayer
Flickable {
    id: page

    width: 800
    height: 600
    contentHeight: sections.height

    Column {
        id: sections

        Repeater {
            model: 3

            Item {
                id: section

                required property int index

                objectName: "section" + index
                height: 700

                InViewWatch {
                    id: watch
                    target: section
                }
                SettledWidth {
                    target: section
                    watch: watch
                    pageWidth: page.width
                }
            }
        }
    }
}
)";

} // namespace

// While a page is resized, only the sections below its visible part wait.
class SettledWidthTest : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        QQmlComponent component(&m_engine);
        component.setData(PageQml, {});
        m_page.reset(qobject_cast<QQuickItem*>(component.create()));
        QVERIFY2(m_page, qPrintable(component.errorString()));
        QTRY_COMPARE(widthOf(2), 800.0);
    }

    void aSectionBelowWaitsForTheEnd()
    {
        m_page->setWidth(700);

        QCOMPARE(widthOf(0), 700.0);
        QCOMPARE(widthOf(2), 800.0);
        QTRY_COMPARE(widthOf(2), 700.0);
    }

    void aWaitingSectionCatchesUpWhenScrolledTo()
    {
        m_page->setWidth(700);
        m_page->setProperty("contentY", 1300);

        QCOMPARE(widthOf(2), 700.0);
    }

    void aSectionAboveFollowsAtOnce()
    {
        m_page->setProperty("contentY", 1450);
        m_page->setWidth(700);

        QCOMPARE(widthOf(0), 700.0);
    }

private:
    [[nodiscard]] qreal widthOf(int section) const
    {
        const QList<QQuickItem*> places =
            m_page->property("contentItem").value<QQuickItem*>()->childItems().constFirst()->childItems();
        const QString name = QStringLiteral("section%1").arg(section);
        for (const QQuickItem* place : places) {
            if (place->objectName() == name) {
                return place->width();
            }
        }
        return -1;
    }

    QQmlEngine m_engine;
    std::unique_ptr<QQuickItem> m_page;
};

QTEST_MAIN(SettledWidthTest)
#include "tst_settled_width.moc"
