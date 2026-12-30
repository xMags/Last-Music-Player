#include <QByteArray>
#include <QFile>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QTest>
#include <QUrl>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

#include "ui/images/ArtworkList.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

// Which moving scene a mood gets.
class MoodSceneTest : public QObject {
    Q_OBJECT

private slots:
    void everyMoodHasAScene_data()
    {
        QTest::addColumn<QString>("mood");
        QTest::addColumn<QString>("scene");
        const auto row = [](const char* mood, const char* scene) {
            QTest::newRow(mood) << QString::fromLatin1(mood) << QString::fromLatin1(scene);
        };
        row("Chill", "chill");
        row("Commute", "commute");
        row("Energize", "energize");
        row("Feel good", "feel-good");
        row("Focus", "focus");
        row("Gaming", "gaming");
        row("Party", "party");
        row("Romance", "romance");
        row("Sad", "sad");
        row("Sleep", "sleep");
        row("Workout", "workout");
        // Another word for one, one that shares its rain, and one without a scene.
        row("Romantic evenings", "romance");
        row("Monsoon", "sad");
        row("Something new", "any");
    }

    void everyMoodHasAScene()
    {
        QFETCH(const QString, mood);
        const std::unique_ptr<QObject> picture = pictureOf(mood);
        QVERIFY(picture);
        QTEST(picture->property("sceneName").toString(), "scene");

        const QUrl shader = picture->property("fragmentShader").toUrl();
        QVERIFY2(QFile::exists(QLatin1Char(':') + shader.path()), qPrintable(shader.toString()));
    }

private:
    std::unique_ptr<QObject> pictureOf(const QString& mood)
    {
        const QString object = lmp::ui::ArtworkList::shared().moodObjectFor(mood);
        QQmlComponent component(&m_engine);
        const QString source = QStringLiteral("import LastMusicPlayer\nMoodScene { mood: \"%1\" }").arg(object);
        component.setData(source.toUtf8(), QUrl());
        std::unique_ptr<QObject> picture(component.create());
        if (!picture) {
            qWarning("%s", qPrintable(component.errorString()));
        }
        return picture;
    }

    QQmlEngine m_engine;
};

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
    QGuiApplication app(argc, argv);
    MoodSceneTest test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}
#include "tst_mood_scene.moc"
