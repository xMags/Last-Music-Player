#include <QDateTime>
#include <QList>
#include <QLocale>
#include <QObject>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QString>
#include <QTest>

#include <algorithm>
#include <memory>

#include "core/model/Track.h"
#include "core/model/CatalogSourceKey.h"
#include "core/playback/QueueLength.h"
#include "ui/tracks/TrackListModel.h"

using lmp::core::Track;
using lmp::ui::TrackListModel;

namespace {

Track song(int number)
{
    Track track;
    track.title = QStringLiteral("Song %1 (Official Video)").arg(number);
    track.artist = QStringLiteral("Artist");
    track.album = QStringLiteral("Album - Single");
    track.durationText = QStringLiteral("3:00");
    track.sourceKind = QStringLiteral("local");
    track.filePath = QStringLiteral("C:/Music/%1.mp3").arg(number);
    return track;
}

// A list of `total` songs served in pages, counting the pages asked for.
class FakePages final : public lmp::ui::TrackPageSource {
public:
    explicit FakePages(int total)
        : m_total(total)
    {
    }

    int count() override { return m_total; }

    QList<Track> page(int offset, int limit) override
    {
        ++pages;
        QList<Track> result;
        for (int i = offset; i < std::min(offset + limit, m_total - shrinkBy); ++i) {
            result.append(song(i));
        }
        return result;
    }

    int pages = 0;
    int shrinkBy = 0;

private:
    int m_total;
};

} // namespace

// The song list model: short lists, pages, display text and row updates.
class TrackListModelTest : public QObject {
    Q_OBJECT

private slots:
    void shortListShowsDisplayText();
    void unknownLengthShowsNothing();
    void aPlayIsNamedByItsDayAndTime();
    void longListLoadsInPages();
    void theSameSongsAgainKeepTheirRows();
    void fetchAllLoadsEverything();
    void fetchAllReadsTheRestAtOnce();
    void aVeryLongListGivesTheSongsAroundTheChosenOne();
    void shrunkenSourceStopsAsking();
    void playingAndLikedChangeOnlyTheirRows();
    void selectionMarksRowsAndClearsOnReplace();
    void rowsMoveOnlyWhenFullyLoaded();
    void aMoveTellsEverySelectedRow();
    void songsThatStayKeepTheirRows();
    void anotherListIsDrawnFromItsStart();
};

void TrackListModelTest::shortListShowsDisplayText()
{
    TrackListModel model;
    model.setTracks({song(1), song(2)});
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.totalCount(), 2);
    const QModelIndex first = model.index(0);
    QCOMPARE(model.data(first, TrackListModel::TitleRole).toString(), QStringLiteral("Song 1"));
    QCOMPARE(model.data(first, TrackListModel::AlbumRole).toString(), QStringLiteral("Album"));
    QCOMPARE(model.data(first, TrackListModel::NumberRole).toInt(), 1);
    QCOMPARE(model.data(first, TrackListModel::SourceKeyRole).toString(), QStringLiteral("local|c:/music/1.mp3"));
    QVERIFY(!model.canFetchMore({}));
    QCOMPARE(model.trackAt(1).title, song(2).title);
}

void TrackListModelTest::unknownLengthShowsNothing()
{
    Track unknown = song(1);
    unknown.durationText = QStringLiteral("0:00");
    TrackListModel model;
    model.setTracks({unknown, song(2)});
    QCOMPARE(model.data(model.index(0), TrackListModel::DurationTextRole).toString(), QString());
    QCOMPARE(model.data(model.index(1), TrackListModel::DurationTextRole).toString(), QStringLiteral("3:00"));
}

void TrackListModelTest::aPlayIsNamedByItsDayAndTime()
{
    const QLocale before;
    const auto restore = qScopeGuard([before] { QLocale::setDefault(before); });
    QLocale::setDefault(QLocale(QLocale::English));

    const QDate today = QDate::currentDate();
    const QTime afternoon(17, 42);
    const auto playedOn = [&](QDate day) {
        Track track = song(1);
        track.lastPlayedAt = QDateTime(day, afternoon).toUTC().toString(Qt::ISODate);
        TrackListModel model;
        model.setTracks({track});
        return model.index(0).data(TrackListModel::PlayedDayRole).toString();
    };
    QCOMPARE(playedOn(today), QStringLiteral("Today"));
    QCOMPARE(playedOn(today.addDays(-1)), QStringLiteral("Yesterday"));
    QCOMPARE(playedOn(today.addDays(-6)), QLocale().standaloneDayName(today.addDays(-6).dayOfWeek()));
    // A week ago the weekday would be today's.
    QVERIFY(playedOn(today.addDays(-7)).startsWith(QString::number(today.addDays(-7).day()) + QLatin1Char(' ')));
    QCOMPARE(playedOn(QDate(2019, 3, 5)), QStringLiteral("5 March 2019"));

    Track track = song(1);
    track.lastPlayedAt = QDateTime(today, afternoon).toUTC().toString(Qt::ISODate);
    TrackListModel model;
    model.setTracks({track, song(2)});
    QCOMPARE(model.index(0).data(TrackListModel::PlayedTimeRole).toString(),
             QLocale::system().toString(afternoon, QLocale::ShortFormat));
    QCOMPARE(model.index(1).data(TrackListModel::PlayedTimeRole).toString(), QString());
}

void TrackListModelTest::longListLoadsInPages()
{
    auto pages = std::make_shared<FakePages>(250);
    TrackListModel model;
    model.setSource(pages);
    QCOMPARE(model.totalCount(), 250);
    QCOMPARE(model.rowCount(), TrackListModel::PageSize);
    QCOMPARE(pages->pages, 1);
    QVERIFY(model.canFetchMore({}));
    model.fetchMore({});
    QCOMPARE(model.rowCount(), 200);
    model.fetchMore({});
    QCOMPARE(model.rowCount(), 250);
    QVERIFY(!model.canFetchMore({}));
    QCOMPARE(pages->pages, 3);
    QCOMPARE(model.data(model.index(249), TrackListModel::NumberRole).toInt(), 250);
}

void TrackListModelTest::theSameSongsAgainKeepTheirRows()
{
    TrackListModel model;
    model.setSource(std::make_shared<FakePages>(250));
    model.fetchMore({});
    QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
    QSignalSpy inserted(&model, &QAbstractItemModel::rowsInserted);

    model.setSource(std::make_shared<FakePages>(250));
    QCOMPARE(reset.count(), 0);
    QCOMPARE(inserted.count(), 0);
    QCOMPARE(model.rowCount(), 200);
    // The new source goes on where the old one stopped.
    model.fetchMore({});
    QCOMPARE(model.rowCount(), 250);

    model.setSource(std::make_shared<FakePages>(249));
    QCOMPARE(reset.count(), 1);
    QCOMPARE(model.totalCount(), 249);
}

void TrackListModelTest::fetchAllLoadsEverything()
{
    auto pages = std::make_shared<FakePages>(330);
    TrackListModel model;
    model.setSource(pages);
    model.fetchAll();
    QCOMPARE(model.rowCount(), 330);
    QCOMPARE(model.tracks().size(), 330);
}

void TrackListModelTest::fetchAllReadsTheRestAtOnce()
{
    auto pages = std::make_shared<FakePages>(3300);
    TrackListModel model;
    model.setSource(pages);
    pages->pages = 0;

    model.fetchAll();

    QCOMPARE(pages->pages, 1);
    QCOMPARE(model.rowCount(), 3300);
}

void TrackListModelTest::aVeryLongListGivesTheSongsAroundTheChosenOne()
{
    TrackListModel model;
    model.setSource(std::make_shared<FakePages>(20000));

    const QList<Track> nearTop = model.queueAround(20);
    QCOMPARE(nearTop.size(), lmp::core::LongestQueue);
    QCOMPARE(nearTop.at(20), model.trackAt(20));
    QCOMPARE(model.queueAround(10000).at(lmp::core::KeptBeforeStart), song(10000));
    QCOMPARE(model.queueAround(19999).constLast(), song(19999));
    QCOMPARE(model.rowCount(), TrackListModel::PageSize);
}

void TrackListModelTest::shrunkenSourceStopsAsking()
{
    auto pages = std::make_shared<FakePages>(150);
    pages->shrinkBy = 60;
    TrackListModel model;
    model.setSource(pages);
    model.fetchAll();
    QCOMPARE(model.rowCount(), 90);
    QCOMPARE(model.totalCount(), 90);
    QVERIFY(!model.canFetchMore({}));
}

void TrackListModelTest::playingAndLikedChangeOnlyTheirRows()
{
    TrackListModel model;
    model.setTracks({song(1), song(2), song(3)});
    QSignalSpy changed(&model, &TrackListModel::dataChanged);
    const QString second = model.data(model.index(1), TrackListModel::SourceKeyRole).toString();

    model.setPlayingKey(second);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(changed.first().at(0).toModelIndex().row(), 1);
    QVERIFY(model.data(model.index(1), TrackListModel::PlayingRole).toBool());
    QVERIFY(!model.data(model.index(0), TrackListModel::PlayingRole).toBool());

    changed.clear();
    model.setPlayingKey(model.data(model.index(2), TrackListModel::SourceKeyRole).toString());
    QCOMPARE(changed.count(), 2);
    QVERIFY(!model.data(model.index(1), TrackListModel::PlayingRole).toBool());

    changed.clear();
    model.setLiked(second, true);
    QCOMPARE(changed.count(), 1);
    QVERIFY(model.data(model.index(1), TrackListModel::LikedRole).toBool());
    model.setLiked(second, true);
    QCOMPARE(changed.count(), 1);
    model.setLiked(QStringLiteral("local|nowhere"), true);
    QCOMPARE(changed.count(), 1);
}

void TrackListModelTest::selectionMarksRowsAndClearsOnReplace()
{
    TrackListModel model;
    model.setTracks({song(1), song(2), song(3)});
    QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
    model.setSelectedRows({0, 2, 7, -1});
    QCOMPARE(changed.count(), 2);
    QVERIFY(model.data(model.index(0), TrackListModel::SelectedRole).toBool());
    QVERIFY(!model.data(model.index(1), TrackListModel::SelectedRole).toBool());
    // Only rows whose state changes are reported.
    model.setSelectedRows({2});
    QCOMPARE(changed.count(), 3);
    model.setTracks({song(4)});
    QVERIFY(!model.data(model.index(0), TrackListModel::SelectedRole).toBool());
}

void TrackListModelTest::rowsMoveOnlyWhenFullyLoaded()
{
    TrackListModel model;
    model.setTracks({song(1), song(2), song(3)});
    QSignalSpy moved(&model, &QAbstractItemModel::rowsMoved);
    QVERIFY(model.moveRow(0, 2));
    QCOMPARE(moved.count(), 1);
    QCOMPARE(model.trackAt(2).filePath, song(1).filePath);
    QCOMPARE(model.data(model.index(2), TrackListModel::NumberRole).toInt(), 3);
    QVERIFY(model.moveRow(2, 0));
    QCOMPARE(model.trackAt(0).filePath, song(1).filePath);
    QVERIFY(!model.moveRow(0, 3));
    QVERIFY(model.moveRow(1, 1));

    // A playing song keeps its mark through the move.
    model.setPlayingKey(lmp::core::catalogSourceKey(song(2)));
    QVERIFY(model.moveRow(1, 0));
    QVERIFY(model.data(model.index(0), TrackListModel::PlayingRole).toBool());

    auto pages = std::make_shared<FakePages>(250);
    model.setSource(pages);
    QVERIFY(!model.moveRow(0, 1));
    model.fetchAll();
    QVERIFY(model.moveRow(0, 1));
}

void TrackListModelTest::aMoveTellsEverySelectedRow()
{
    TrackListModel model;
    model.setTracks({song(1), song(2), song(3), song(4), song(5)});
    model.setSelectedRows({0, 4});
    QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
    QVERIFY(model.moveRow(2, 3));
    // Rows 0 and 4 are outside the move, and still hear that they are no
    // longer selected.
    QSet<int> told;
    for (const QList<QVariant>& signal : std::as_const(changed)) {
        const int top = signal.at(0).value<QModelIndex>().row();
        const int bottom = signal.at(1).value<QModelIndex>().row();
        const QList<int> roles = signal.at(2).value<QList<int>>();
        if (!roles.contains(TrackListModel::SelectedRole)) {
            continue;
        }
        for (int row = top; row <= bottom; ++row) {
            told.insert(row);
        }
    }
    QVERIFY(told.contains(0));
    QVERIFY(told.contains(4));
    QVERIFY(!model.data(model.index(0), TrackListModel::SelectedRole).toBool());
    QVERIFY(!model.data(model.index(4), TrackListModel::SelectedRole).toBool());
}

void TrackListModelTest::songsThatStayKeepTheirRows()
{
    TrackListModel model;
    model.setTracks({song(1), song(2), song(3)});
    model.setPlayingKey(lmp::core::catalogSourceKey(song(3)));
    model.setSelectedRows({1});
    QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
    QSignalSpy inserted(&model, &QAbstractItemModel::rowsInserted);
    QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);

    // One comes first, one goes, one has a better cover.
    Track better = song(3);
    better.artworkUrl = QStringLiteral("https://covers.example.test/3.jpg");
    model.setTracks({song(9), song(1), better});
    QCOMPARE(reset.count(), 0);
    QCOMPARE(inserted.count(), 1);
    QCOMPARE(removed.count(), 1);
    QCOMPARE(model.totalCount(), 3);
    QCOMPARE(model.trackAt(2).artworkUrl, better.artworkUrl);
    QCOMPARE(model.data(model.index(1), TrackListModel::NumberRole).toInt(), 2);
    QVERIFY(model.data(model.index(2), TrackListModel::PlayingRole).toBool());
    QVERIFY(!model.data(model.index(1), TrackListModel::SelectedRole).toBool());

    // The songs are still found by their keys.
    model.setLiked(lmp::core::catalogSourceKey(song(1)), true);
    QVERIFY(model.trackAt(1).liked);
}

void TrackListModelTest::anotherListIsDrawnFromItsStart()
{
    TrackListModel model;
    model.setTracks({song(1), song(2)});
    QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
    model.setTracks({song(3), song(4)});
    QCOMPARE(reset.count(), 1);
    QCOMPARE(model.count(), 2);
    QCOMPARE(model.trackAt(0).filePath, song(3).filePath);
}

QTEST_GUILESS_MAIN(TrackListModelTest)
#include "tst_track_list_model.moc"
