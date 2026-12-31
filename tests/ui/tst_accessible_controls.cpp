#include <QAccessible>
#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "ui/motion/MotionEffects.h"
#include "ui/shell/AppRoot.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

// What a screen reader is told about the shared controls.
class AccessibleControlsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void slidersSayTheirValueInWords();
    void aSettingsRowIsOneNamedCheckBox();
    void aTickedChoiceSaysSo();
    void fieldsAreNamedAfterTheirLabels();
    void selectsAreNamedAndSayTheChoice();

private:
    // The control `source` describes, shown in the window.
    [[nodiscard]] QQuickItem* create(const QByteArray& source);
    [[nodiscard]] static QString text(QObject* item, QAccessible::Text kind);
    // What each field is called: its name, or for a password its description.
    [[nodiscard]] static QStringList fieldNames(QQuickItem* parent);

    lmp::ui::MotionEffects m_effects;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    QQmlEngine m_engine;
    QQuickWindow m_window;
};

void AccessibleControlsTest::initTestCase()
{
    m_app = std::make_unique<lmp::ui::AppRoot>(lmp::ui::AppRoot::Parts{.effects = &m_effects});
    lmp::ui::AppRoot::registerInstance(m_app.get());
    QAccessible::setActive(true);
}

QQuickItem* AccessibleControlsTest::create(const QByteArray& source)
{
    QQmlComponent component(&m_engine);
    component.setData("import QtQuick\nimport QtQuick.Templates as T\nimport LastMusicPlayer\n" + source, QUrl());
    auto* item = qobject_cast<QQuickItem*>(component.create());
    if (item == nullptr) {
        qWarning() << component.errorString();
        return nullptr;
    }
    item->setParent(&m_window);
    item->setParentItem(m_window.contentItem());
    return item;
}

QString AccessibleControlsTest::text(QObject* item, QAccessible::Text kind)
{
    QAccessibleInterface* interface = QAccessible::queryAccessibleInterface(item);
    return interface != nullptr ? interface->text(kind) : QString();
}

QStringList AccessibleControlsTest::fieldNames(QQuickItem* parent)
{
    QStringList names;
    for (QQuickItem* child : parent->childItems()) {
        if (child->inherits("QQuickTextInput")) {
            const QString name = text(child, QAccessible::Name);
            names.append(name.isEmpty() ? text(child, QAccessible::Description) : name);
        }
        names.append(fieldNames(child));
    }
    return names;
}

void AccessibleControlsTest::slidersSayTheirValueInWords()
{
    QQuickItem* slider = create("AppSlider { sourceValue: 0.25; valueText: '0:50 of 3:20'; Accessible.name: 'Seek' }");
    QVERIFY(slider != nullptr);
    QAccessibleInterface* interface = QAccessible::queryAccessibleInterface(slider);
    QVERIFY(interface != nullptr);
    QCOMPARE(interface->role(), QAccessible::Slider);
    QCOMPARE(interface->text(QAccessible::Name), QStringLiteral("Seek"));
    QCOMPARE(interface->text(QAccessible::Description), QStringLiteral("0:50 of 3:20"));
    QVERIFY(interface->valueInterface() != nullptr);
    QCOMPARE(interface->valueInterface()->currentValue().toDouble(), 0.25);
}

void AccessibleControlsTest::aSettingsRowIsOneNamedCheckBox()
{
    QQuickItem* row = create("SettingsSwitchRow { title: 'Autoplay'; description: 'Goes on'; checked: true }");
    QVERIFY(row != nullptr);
    QAccessibleInterface* interface = QAccessible::queryAccessibleInterface(row);
    QVERIFY(interface != nullptr);
    QCOMPARE(interface->role(), QAccessible::CheckBox);
    QCOMPARE(interface->text(QAccessible::Name), QStringLiteral("Autoplay"));
    QCOMPARE(interface->text(QAccessible::Description), QStringLiteral("Goes on"));
    QVERIFY(interface->state().checkable);
    QVERIFY(interface->state().checked);
    for (int index = 0; index < interface->childCount(); ++index) {
        QVERIFY(interface->child(index)->role() != QAccessible::CheckBox);
    }
}

void AccessibleControlsTest::aTickedChoiceSaysSo()
{
    QQuickItem* row = create("SettingsTick { text: 'FLAC'; checked: true }");
    QVERIFY(row != nullptr);
    QAccessibleInterface* interface = QAccessible::queryAccessibleInterface(row);
    QVERIFY(interface != nullptr);
    QVERIFY(interface->state().checkable);
    QVERIFY(interface->state().checked);
}

void AccessibleControlsTest::fieldsAreNamedAfterTheirLabels()
{
    m_window.resize(800, 600);
    QQuickItem* host = create("Item { TextPromptDialog { objectName: 'dialog'; fieldLabel: 'Name';"
                              " Component.onCompleted: open() } }");
    QVERIFY(host != nullptr);
    QTRY_COMPARE(fieldNames(m_window.contentItem()), QStringList{QStringLiteral("Name")});

    QQuickItem* key = create("DialogField { label: 'Key'; hint: 'Where to find it'; secret: true }");
    QVERIFY(key != nullptr);
    QCOMPARE(fieldNames(key), QStringList{QStringLiteral("Key. Where to find it")});
    key->setProperty("error", QStringLiteral("Not this one"));
    QCOMPARE(fieldNames(key), QStringList{QStringLiteral("Key. Not this one")});

    QQuickItem* search = create("SearchField { placeholderText: 'Search songs' }");
    QVERIFY(search != nullptr);
    QCOMPARE(fieldNames(search), QStringList{QStringLiteral("Search songs")});
}

void AccessibleControlsTest::selectsAreNamedAndSayTheChoice()
{
    QQuickItem* select = create("AppSelect { model: ['Title', 'Artist']; currentIndex: 1; Accessible.name: 'Sort by' }");
    QVERIFY(select != nullptr);
    QCOMPARE(text(select, QAccessible::Name), QStringLiteral("Sort by"));
    QCOMPARE(text(select, QAccessible::Description), QStringLiteral("Artist"));
}

QTEST_MAIN(AccessibleControlsTest)
#include "tst_accessible_controls.moc"
