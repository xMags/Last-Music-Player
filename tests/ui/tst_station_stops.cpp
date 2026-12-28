#include <QTest>

#include "core/addon/AddonSongIdentity.h"
#include "ui/broadcasts/StationStopModel.h"
#include "ui/broadcasts/StationStops.h"
#include "ui/images/RadioArt.h"

using lmp::core::Track;
using lmp::core::stations::Sound;
using lmp::ui::StationStop;
using lmp::ui::StationStopModel;

namespace {

[[nodiscard]] QList<Track> stations(const QString& line, int count)
{
    QList<Track> tracks;
    for (int number = 0; number < count; ++number) {
        Track track;
        track.title = QStringLiteral("Number %1%2").arg(line.left(1)).arg(number);
        track.artist = line;
        tracks.append(track);
    }
    return tracks;
}

[[nodiscard]] QStringList titlesOf(const QList<Track>& tracks)
{
    QStringList titles;
    for (const Track& track : tracks) {
        titles.append(track.title);
    }
    return titles;
}

} // namespace

// How the stations of a country are laid out on the Live radio page.
class StationStopsTest : public QObject {
    Q_OBJECT

private slots:
    void popularFirstThenTheFullestSounds();
    void noStationsLeaveThePopularStop();
    void aSoundsRadioStandsOnceInItsOwnColours();
    void looksStayApart();
    void onlyFullRows();
};

void StationStopsTest::popularFirstThenTheFullestSounds()
{
    const QList<Track> all = stations(QStringLiteral("Jazz"), 6) + stations(QStringLiteral("Rock"), 9)
        + stations(QStringLiteral("Metal"), 4) + stations(QStringLiteral("India"), 70);
    const QList<StationStop> stops = lmp::ui::stationStops(all);
    QCOMPARE(stops.size(), 3);
    QCOMPARE(stops.at(0).sound, Sound::Unknown);
    QCOMPARE(stops.at(0).stations.size(), all.size());
    QCOMPARE(stops.at(0).stations.first().title, all.first().title);
    QCOMPARE(stops.at(1).sound, Sound::Rock);
    QCOMPARE(stops.at(1).stations.size(), 9);
    QCOMPARE(stops.at(2).sound, Sound::Jazz);
}

void StationStopsTest::noStationsLeaveThePopularStop()
{
    const QList<StationStop> stops = lmp::ui::stationStops({});
    QCOMPARE(stops.size(), 1);
    QVERIFY(stops.first().stations.isEmpty());
}

void StationStopsTest::aSoundsRadioStandsOnceInItsOwnColours()
{
    // Tamil and Telugu have a radio in common.
    StationStopModel model;
    model.setStops({{Sound::Unknown, {}}, {Sound::Tamil, {}}, {Sound::Telugu, {}}});
    QCOMPARE(model.count(), 3);
    const auto value = [&model](int row, int role) { return model.data(model.index(row), role); };
    QCOMPARE(value(1, StationStopModel::NameRole).toString(), QStringLiteral("Tamil"));
    QCOMPARE(value(1, StationStopModel::PictureRole), value(2, StationStopModel::PictureRole));
    QVERIFY(value(1, StationStopModel::EdgeRole) != value(2, StationStopModel::EdgeRole));
}

void StationStopsTest::looksStayApart()
{
    // Many stations of one sound with four radios.
    const QList<Track> before = stations(QStringLiteral("Bollywood"), 60);
    const QList<Track> after = lmp::ui::withLooksApart(before, before.size());
    QStringList sortedBefore = titlesOf(before);
    QStringList sortedAfter = titlesOf(after);
    sortedBefore.sort();
    sortedAfter.sort();
    QCOMPARE(sortedAfter, sortedBefore);

    int neighbours = 0;
    for (qsizetype place = 1; place < after.size() - 12; ++place) {
        const lmp::ui::RadioLook look = lmp::ui::radioLookOf(after.at(place));
        neighbours += look == lmp::ui::radioLookOf(after.at(place - 1)) ? 1 : 0;
    }
    QCOMPARE(neighbours, 0);

    // Fewer of them are the same ones from the start.
    QCOMPARE(titlesOf(lmp::ui::withLooksApart(before, 20)), titlesOf(after).first(20));
}

void StationStopsTest::onlyFullRows()
{
    const QList<Track> thirteen = stations(QStringLiteral("Jazz"), 13);
    QCOMPARE(lmp::ui::fullRowsOf(thirteen, 5).size(), 10);
    QCOMPARE(lmp::ui::fullRowsOf(thirteen, 13).size(), 13);
    QCOMPARE(lmp::ui::fullRowsOf(thirteen, 20).size(), 13);
    // Before the page has said how many fit.
    QCOMPARE(lmp::ui::fullRowsOf(thirteen, 0).size(), 13);
}

QTEST_GUILESS_MAIN(StationStopsTest)
#include "tst_station_stops.moc"
