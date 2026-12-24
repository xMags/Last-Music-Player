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

// Two countries, narrowed by the search as a view model would.
constexpr char PickerQml[] = R"(
import QtQuick
import LastMusicPlayer
CountryPicker {
    readonly property var all: [
        { name: "Worldwide", code: "", selected: true },
        { name: "Brazil", code: "br", selected: false },
        { name: "India", code: "in", selected: false }
    ]
    text: "Worldwide"
    choices: all.filter(choice => choice.name.toLowerCase().includes(searchText))
    onSearchEdited: text => searchText = text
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

// The country list: opens under its button, is searched by typing and
// reports the chosen country's code.
class CountryPickerTest : public QObject {
    Q_OBJECT

private slots:
    void typingNarrowsTheListAndAClickChooses()
    {
        // The flyout asks App for the window's blurred backdrop.
        lmp::ui::MotionEffects effects;
        lmp::ui::AppRoot app(lmp::ui::AppRoot::Parts{.effects = &effects});
        lmp::ui::AppRoot::registerInstance(&app);
        QQmlEngine engine;
        QQuickWindow window;
        window.resize(900, 700);
        QQmlComponent component(&engine);
        component.setData(PickerQml, QUrl());
        std::unique_ptr<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));
        auto* picker = qobject_cast<QQuickItem*>(object.get());
        QVERIFY(picker);
        picker->setParentItem(window.contentItem());
        picker->setPosition({600, 40});
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QSignalSpy chosen(picker, SIGNAL(chosen(QString)));

        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, centreOf(picker));
        QTRY_VERIFY(findText(window.contentItem(), QStringLiteral("Brazil")));
        QVERIFY(findText(window.contentItem(), QStringLiteral("India")));

        // Opening puts the caret in the search field.
        QTRY_VERIFY(window.activeFocusItem() != nullptr
                    && window.activeFocusItem()->property("placeholderText").isValid());
        for (const char key : {'i', 'n', 'd'}) {
            QTest::keyClick(&window, key);
        }
        QTRY_VERIFY(!findText(window.contentItem(), QStringLiteral("Brazil")));

        // The list has risen into place once the opening animation is over.
        QTest::qWait(400);
        QQuickItem* india = findText(window.contentItem(), QStringLiteral("India"));
        QVERIFY(india);
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, centreOf(india));
        QCOMPARE(chosen.count(), 1);
        QCOMPARE(chosen.first().first().toString(), QStringLiteral("in"));
        QTRY_VERIFY(!findText(window.contentItem(), QStringLiteral("India")));
    }
};

QTEST_MAIN(CountryPickerTest)
#include "tst_country_picker.moc"
