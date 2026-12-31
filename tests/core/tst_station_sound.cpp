#include <QTest>

#include "core/stations/StationSound.h"

using lmp::core::stations::Sound;
namespace stations = lmp::core::stations;

// What a radio station plays, told from its name, its languages and its tags.
class StationSoundTest : public QObject {
    Q_OBJECT

private slots:
    void everyLabelReadsBackAsItself();
    void everySoundHasAnIdOfItsOwn();
    void lines_data();
    void lines();
    void sounds_data();
    void sounds();
};

void StationSoundTest::everyLabelReadsBackAsItself()
{
    for (const Sound sound : stations::allSounds()) {
        const QString label = stations::soundLabel(sound);
        QVERIFY(!label.isEmpty());
        QVERIFY2(stations::soundOf({}, label) == sound, qPrintable(label));
    }
}

void StationSoundTest::everySoundHasAnIdOfItsOwn()
{
    QSet<QString> ids;
    for (const Sound sound : stations::allSounds()) {
        ids.insert(stations::soundId(sound));
    }
    QCOMPARE(ids.size(), stations::allSounds().size());
    QCOMPARE(stations::soundId(Sound::OldHindi), QStringLiteral("old-hindi"));
    QCOMPARE(stations::soundId(Sound::Drama), QStringLiteral("drama"));
    QCOMPARE(stations::soundId(Sound::Ghazal), QStringLiteral("ghazal"));
    QCOMPARE(stations::soundId(Sound::TwoThousands), QStringLiteral("2000s"));
    QVERIFY(stations::soundId(Sound::Unknown).isEmpty());
}

void StationSoundTest::lines_data()
{
    QTest::addColumn<QStringList>("languages");
    QTest::addColumn<QStringList>("tags");
    QTest::addColumn<QString>("line");

    QTest::newRow("two sounds") << QStringList{QStringLiteral("english")}
                                << QStringList{QStringLiteral("smooth jazz"), QStringLiteral("chillout")}
                                << QStringLiteral("Jazz, Chill");
    QTest::newRow("a language that is a sound") << QStringList{QStringLiteral("tamil")} << QStringList{} << QStringLiteral("Tamil");
    QTest::newRow("news in a language") << QStringList{QStringLiteral("hindi")} << QStringList{QStringLiteral("news")}
                                        << QStringLiteral("News, Hindi");
    QTest::newRow("nothing said") << QStringList{} << QStringList{QStringLiteral("fm"), QStringLiteral("local")} << QString();
}

void StationSoundTest::lines()
{
    QFETCH(const QStringList, languages);
    QFETCH(const QStringList, tags);
    QFETCH(const QString, line);
    QCOMPARE(stations::stationLine(languages, tags), line);
}

void StationSoundTest::sounds_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("line");
    QTest::addColumn<int>("sound");

    const auto row = [](const char* what, const char* name, const char* line, Sound sound) {
        QTest::newRow(what) << QString::fromLatin1(name) << QString::fromLatin1(line) << static_cast<int>(sound);
    };
    row("the name before the line", "Smooth Jazz 24/7", "Pop, Rock", Sound::Jazz);
    row("the line", "Radio One", "Rock", Sound::Rock);
    row("the first of a tie", "Radio One", "Jazz, Chill", Sound::Jazz);
    row("neither", "Radio One", "India", Sound::Unknown);
    row("nothing", "", "", Sound::Unknown);
}

void StationSoundTest::sounds()
{
    QFETCH(const QString, name);
    QFETCH(const QString, line);
    QFETCH(const int, sound);
    QCOMPARE(static_cast<int>(stations::soundOf(name, line)), sound);
}

QTEST_GUILESS_MAIN(StationSoundTest)
#include "tst_station_sound.moc"
