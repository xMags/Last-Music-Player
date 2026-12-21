#include <QByteArray>
#include <QFont>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QString>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

// Text.NativeRendering and Text.CurveRendering.
constexpr int NativeRendering = 1;
constexpr int CurveRendering = 2;

} // namespace

// AppText draws text below 20px with the system rasteriser, whatever its
// weight, and text from 20px up from its outlines.
class AppTextTest : public QObject {
    Q_OBJECT

private slots:
    void renderTypeFollowsTheSize_data()
    {
        QTest::addColumn<QString>("fontSetting");
        QTest::addColumn<int>("renderType");
        QTest::newRow("description 12px") << QStringLiteral("font.pixelSize: 12") << NativeRendering;
        QTest::newRow("body 14px") << QStringLiteral("font.pixelSize: 14") << NativeRendering;
        QTest::newRow("bold label 11px") << QStringLiteral("font.pixelSize: 11; font.weight: Font.Bold") << NativeRendering;
        QTest::newRow("song title 14px") << QStringLiteral("font.pixelSize: 14; font.weight: Font.DemiBold") << NativeRendering;
        QTest::newRow("regular 15px") << QStringLiteral("font.pixelSize: 15") << NativeRendering;
        QTest::newRow("bold 19px") << QStringLiteral("font.pixelSize: 19; font.weight: Font.Bold") << NativeRendering;
        QTest::newRow("regular 20px") << QStringLiteral("font.pixelSize: 20") << CurveRendering;
        QTest::newRow("bold 24px") << QStringLiteral("font.pixelSize: 24; font.weight: Font.Bold") << CurveRendering;
        QTest::newRow("greeting 44px") << QStringLiteral("font.pixelSize: 44") << CurveRendering;
        QTest::newRow("in points, 16px") << QStringLiteral("font.pointSize: 12") << NativeRendering;
        QTest::newRow("in points, 20px") << QStringLiteral("font.pointSize: 15") << CurveRendering;
    }

    void renderTypeFollowsTheSize()
    {
        QFETCH(QString, fontSetting);
        QFETCH(int, renderType);
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(QStringLiteral("import QtQuick\nimport LastMusicPlayer\nAppText { text: \"Magneto\"; %1 }").arg(fontSetting).toUtf8(),
                          QUrl());
        std::unique_ptr<QObject> text(component.create());
        QVERIFY2(text, qPrintable(component.errorString()));
        QCOMPARE(text->property("renderType").toInt(), renderType);
    }

    // Scripts whose fonts hint badly are drawn unhinted, and the item goes
    // back to the pixel grid when it is given other text.
    void hintingFollowsTheScript_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<bool>("hinted");
        QTest::newRow("english") << QStringLiteral("Sita Ram") << true;
        QTest::newRow("cyrillic") << QString::fromUtf8("Привет") << true;
        QTest::newRow("arabic") << QString::fromUtf8("العربية") << true;
        QTest::newRow("hindi") << QString::fromUtf8("जुड़ी जोड़ी") << false;
        QTest::newRow("hindi in english") << QString::fromUtf8("Judi (जोड़ी)") << false;
        QTest::newRow("tamil") << QString::fromUtf8("தமிழ்") << false;
        QTest::newRow("japanese") << QString::fromUtf8("歌") << false;
        QTest::newRow("rare chinese") << QString::fromUcs4(U"\U00020000") << false;
    }

    void hintingFollowsTheScript()
    {
        QFETCH(QString, text);
        QFETCH(bool, hinted);
        const auto hinting = [](const QObject& item) { return item.property("font").value<QFont>().hintingPreference(); };
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData("import QtQuick\nimport LastMusicPlayer\nAppText { property bool strong: false; font.pixelSize: 14;"
                          " font.family: \"Segoe UI Variable Text\"; font.weight: strong ? Font.DemiBold : Font.Normal }",
                          QUrl());
        std::unique_ptr<QObject> item(component.create());
        QVERIFY2(item, qPrintable(component.errorString()));
        item->setProperty("text", text);
        QCOMPARE(hinting(*item), hinted ? QFont::PreferVerticalHinting : QFont::PreferNoHinting);
        // The item's own font settings still apply.
        item->setProperty("strong", true);
        const QFont strong = item->property("font").value<QFont>();
        QCOMPARE(strong.weight(), QFont::DemiBold);
        QCOMPARE(strong.variableAxisValue(QFont::Tag("wght")), 600.0f);
        QCOMPARE(hinting(*item), hinted ? QFont::PreferVerticalHinting : QFont::PreferNoHinting);
        item->setProperty("text", QStringLiteral("Magneto"));
        QCOMPARE(hinting(*item), QFont::PreferVerticalHinting);
    }

    // An item that switches its whole font keeps switching it.
    void hintingKeepsTheFontBinding()
    {
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(QString::fromUtf8("import QtQuick\nimport LastMusicPlayer\nAppText { property bool chosen: false; text: \"हिन्दी\";"
                                            " font: chosen ? Theme.settingsButtonLabel : Theme.optionLabel }")
                              .toUtf8(),
                          QUrl());
        std::unique_ptr<QObject> item(component.create());
        QVERIFY2(item, qPrintable(component.errorString()));
        const QFont before = item->property("font").value<QFont>();
        QCOMPARE(before.hintingPreference(), QFont::PreferNoHinting);
        item->setProperty("chosen", true);
        const QFont after = item->property("font").value<QFont>();
        QVERIFY(after.weight() != before.weight() || after.pixelSize() != before.pixelSize());
        QCOMPARE(after.hintingPreference(), QFont::PreferNoHinting);
    }

    // A weight set on the item reaches Segoe UI Variable's weight axis, which
    // Qt would otherwise round to Regular or Bold; other fonts keep no axis.
    void weightReachesTheVariableAxis_data()
    {
        QTest::addColumn<QString>("family");
        QTest::addColumn<int>("weight");
        QTest::addColumn<bool>("hasAxis");
        QTest::newRow("variable semibold") << QStringLiteral("Segoe UI Variable Text") << 600 << true;
        QTest::newRow("variable medium") << QStringLiteral("Segoe UI Variable Text") << 500 << true;
        QTest::newRow("classic semibold") << QStringLiteral("Segoe UI") << 600 << false;
    }

    void weightReachesTheVariableAxis()
    {
        QFETCH(QString, family);
        QFETCH(int, weight);
        QFETCH(bool, hasAxis);
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(QStringLiteral("import QtQuick\nimport LastMusicPlayer\nAppText { text: \"Magneto\"; font.pixelSize: 14; font.family: \"%1\"; font.weight: %2 }")
                              .arg(family)
                              .arg(weight)
                              .toUtf8(),
                          QUrl());
        std::unique_ptr<QObject> text(component.create());
        QVERIFY2(text, qPrintable(component.errorString()));
        const QFont font = text->property("font").value<QFont>();
        QCOMPARE(font.variableAxisTags().contains(QFont::Tag("wght")), hasAxis);
        if (hasAxis) {
            QCOMPARE(font.variableAxisValue(QFont::Tag("wght")), static_cast<float>(weight));
        }
        // Changing the weight later moves the axis with it.
        text->setProperty("font", [&font]() {
            QFont bolder = font;
            bolder.setWeight(QFont::Bold);
            return bolder;
        }());
        const QFont after = text->property("font").value<QFont>();
        if (hasAxis) {
            QCOMPARE(after.variableAxisValue(QFont::Tag("wght")), 700.0f);
        }
    }
};

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
    QGuiApplication app(argc, argv);
    AppTextTest test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}
#include "tst_app_text.moc"
