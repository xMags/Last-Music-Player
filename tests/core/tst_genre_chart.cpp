#include <QObject>
#include <QString>
#include <QTest>

#include "core/catalog/GenreChart.h"

using lmp::core::catalog::ChartDescriptor;
using lmp::core::catalog::ChartKind;
using lmp::core::catalog::genreChartFor;
using lmp::core::catalog::ResourceType;

namespace {

[[nodiscard]] ChartDescriptor chartOf(const QString& name, ChartKind kind = ChartKind::Genre,
                                      ResourceType type = ResourceType::Song)
{
    return {.ref = {.region = QStringLiteral("in"), .kind = kind, .id = name, .resourceType = type},
            .name = name,
            .title = name,
            .subtitle = {},
            .regionName = {}};
}

} // namespace

class GenreChartTest : public QObject {
    Q_OBJECT

private slots:
    void aGenreFindsItsChart_data()
    {
        QTest::addColumn<QString>("genre");
        QTest::addColumn<QString>("chart");

        QTest::newRow("same name") << "Pop" << "Pop";
        QTest::newRow("written another way") << "Hip-hop" << "Hip-Hop/Rap";
        QTest::newRow("one of two") << "Dance & electronic" << "Electronic";
        QTest::newRow("whole sign") << "R&B" << "R&B/Soul";
        QTest::newRow("plural") << "Soundtracks" << "Soundtrack";
        QTest::newRow("fewest other genres") << "Soul" << "Soul";
        QTest::newRow("a genre of its own") << "Carnatic classical" << "";
        QTest::newRow("no chart") << "Jazz" << "";
        QTest::newRow("no name") << "" << "";
    }

    void aGenreFindsItsChart()
    {
        QFETCH(QString, genre);
        QFETCH(QString, chart);

        const QList<ChartDescriptor> charts{
            chartOf(QStringLiteral("Pop"), ChartKind::City), chartOf(QStringLiteral("Pop")),
            chartOf(QStringLiteral("Hip-Hop/Rap")),          chartOf(QStringLiteral("Electronic")),
            chartOf(QStringLiteral("R&B/Soul")),             chartOf(QStringLiteral("Soul")),
            chartOf(QStringLiteral("Soundtrack")),           chartOf(QStringLiteral("Classical")),
            chartOf(QStringLiteral("Jazz"), ChartKind::Genre, ResourceType::Album),
        };
        const std::optional<ChartDescriptor> found = genreChartFor(charts, genre);
        QCOMPARE(found ? found->name : QString(), chart);
        QVERIFY(!found || found->ref.kind == ChartKind::Genre);
    }
};

QTEST_GUILESS_MAIN(GenreChartTest)
#include "tst_genre_chart.moc"
