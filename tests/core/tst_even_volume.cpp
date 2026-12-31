#include <QFile>
#include <QHash>
#include <QMutex>
#include <QTest>

#include <cmath>
#include <memory>

#include "PlayerFixture.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/playback/EvenVolume.h"
#include "core/playback/HttpStreamDownloader.h"
#include "core/playback/SongLoudnessFinder.h"
#include "platform/ILoudnessReader.h"

using lmp::core::EvenVolume;
using lmp::core::Failure;
using lmp::core::FailureKind;
using lmp::core::PlayerController;
using lmp::core::Result;
using lmp::core::SongLoudnessFinder;
using lmp::core::Track;

namespace {

// Says what the test gave it, by file name.
class FakeLoudnessReader final : public lmp::platform::ILoudnessReader {
public:
    [[nodiscard]] Result<double> measure(const QString& filePath, const std::stop_token& /*stop*/) const override
    {
        const QMutexLocker lock(&m_mutex);
        const QString name = QFileInfo(filePath).fileName();
        m_asked.append(name);
        const auto known = m_loudness.constFind(name);
        if (known == m_loudness.constEnd()) {
            return Failure::of(FailureKind::Unknown, QStringLiteral("unreadable"));
        }
        return known.value();
    }

    void set(const QString& name, double loudness)
    {
        const QMutexLocker lock(&m_mutex);
        m_loudness.insert(name, loudness);
    }
    [[nodiscard]] QStringList asked() const
    {
        const QMutexLocker lock(&m_mutex);
        return m_asked;
    }

private:
    mutable QMutex m_mutex;
    mutable QStringList m_asked;
    QHash<QString, double> m_loudness;
};

class FakeDownloader final : public lmp::core::IStreamDownloader {
public:
    [[nodiscard]] QFuture<Result<QString>> download(const QUrl& /*streamUrl*/, const QString& partPath) override
    {
        ++calls;
        QFile file(partPath);
        const bool isWritten = file.open(QIODevice::WriteOnly) && file.write("sound") > 0;
        lastFolder = QFileInfo(partPath).absolutePath();
        return QtFuture::makeReadyValueFuture(
            isWritten ? Result<QString>(QStringLiteral(".m4a"))
                      : Result<QString>(Failure::of(FailureKind::Unknown, QStringLiteral("not written"))));
    }

    int calls = 0;
    QString lastFolder;
};

[[nodiscard]] double gainFor(double loudness)
{
    return std::pow(10.0, (EvenVolume::TargetLoudness - loudness) / 20.0);
}

[[nodiscard]] bool isNear(double value, double expected)
{
    return std::abs(value - expected) < 0.001;
}

} // namespace

class EvenVolumeTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void loudAndQuietSongsComeOutAlike();
    void theNextSongIsMeasuredAhead();
    void nothingChangesWhileItIsOff();
    void quietSongsStopAtFullVolume();
    void whatCannotBeMeasuredPlaysAsATypicalSong();
    void streamsAreFetchedAndThrownAway();
    void nothingIsFetchedWhenDataCosts();
    void stationsAndEpisodesAreNotMeasured();
    void closingWhileASongIsMeasuredIsSafe();

private:
    void play(const Track& track, const QList<Track>& context = {});
    [[nodiscard]] double heard() const { return m_fixture->audio.volumes.last(); }

    std::unique_ptr<PlayerFixture> m_fixture;
    std::unique_ptr<PlayerController> m_player;
    FakeLoudnessReader m_reader;
    std::unique_ptr<FakeDownloader> m_downloader;
    std::unique_ptr<SongLoudnessFinder> m_finder;
    std::unique_ptr<EvenVolume> m_evenVolume;
    bool m_isOn = true;
    bool m_mayFetch = true;
};

void EvenVolumeTest::init()
{
    m_isOn = true;
    m_mayFetch = true;
    m_fixture = std::make_unique<PlayerFixture>();
    m_player = m_fixture->makeController();
    m_player->setVolume(0.5);
    m_downloader = std::make_unique<FakeDownloader>();
    m_finder = std::make_unique<SongLoudnessFinder>(SongLoudnessFinder::Dependencies{
        m_fixture->resolver, *m_downloader, m_reader, [this] { return m_mayFetch; }});
    m_evenVolume = std::make_unique<EvenVolume>(*m_player, *m_finder, [this] { return m_isOn; });
}

void EvenVolumeTest::cleanup()
{
    m_evenVolume.reset();
    m_finder.reset();
    m_downloader.reset();
    m_player.reset();
    m_fixture.reset();
}

void EvenVolumeTest::play(const Track& track, const QList<Track>& context)
{
    m_player->playInContext(track, context.isEmpty() ? QList<Track>{track} : context);
    settle();
    m_fixture->audio.start();
    settle();
}

void EvenVolumeTest::loudAndQuietSongsComeOutAlike()
{
    m_reader.set(QStringLiteral("Loud.mp3"), -8.0);
    m_reader.set(QStringLiteral("Quiet.mp3"), -20.0);
    const QList<Track> songs = m_fixture->songs({QStringLiteral("Loud"), QStringLiteral("Quiet")});
    play(songs.at(0), songs);
    QTRY_VERIFY(isNear(heard(), 0.5 * gainFor(-8.0)));
    QTRY_VERIFY(m_finder->loudnessOf(songs.at(1)).has_value());
    // What the listener set is left as it is.
    QCOMPARE(m_player->volume(), 0.5);

    m_player->next();
    settle();
    QVERIFY(isNear(heard(), 0.5 * gainFor(-20.0)));
}

void EvenVolumeTest::theNextSongIsMeasuredAhead()
{
    m_reader.set(QStringLiteral("A.mp3"), -8.0);
    m_reader.set(QStringLiteral("B.mp3"), -9.0);
    m_reader.set(QStringLiteral("C.mp3"), -9.0);
    const QList<Track> songs = m_fixture->songs({QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")});
    const qsizetype before = m_reader.asked().size();
    play(songs.at(0), songs);
    QTRY_COMPARE(m_reader.asked().mid(before), QStringList({QStringLiteral("A.mp3"), QStringLiteral("B.mp3")}));

    // Nothing is measured twice.
    m_player->next();
    settle();
    m_fixture->audio.start();
    QTRY_COMPARE(m_reader.asked().size() - before, 3);
    QCOMPARE(m_reader.asked().last(), QStringLiteral("C.mp3"));
}

void EvenVolumeTest::nothingChangesWhileItIsOff()
{
    m_isOn = false;
    m_reader.set(QStringLiteral("Loud.mp3"), -8.0);
    const qsizetype before = m_reader.asked().size();
    play(m_fixture->song(QStringLiteral("Loud")));
    QCOMPARE(heard(), 0.5);
    QCOMPARE(m_reader.asked().size(), before);

    m_isOn = true;
    m_evenVolume->refresh();
    QTRY_VERIFY(isNear(heard(), 0.5 * gainFor(-8.0)));
    m_isOn = false;
    m_evenVolume->refresh();
    QTRY_VERIFY(isNear(heard(), 0.5));
}

void EvenVolumeTest::quietSongsStopAtFullVolume()
{
    m_reader.set(QStringLiteral("Quiet.mp3"), -26.0);
    m_player->setVolume(0.9);
    play(m_fixture->song(QStringLiteral("Quiet")));
    QTRY_COMPARE(heard(), 1.0);

    m_player->setMuted(true);
    QCOMPARE(heard(), 0.0);
}

void EvenVolumeTest::whatCannotBeMeasuredPlaysAsATypicalSong()
{
    const qsizetype before = m_reader.asked().size();
    play(m_fixture->song(QStringLiteral("Broken")));
    QTRY_COMPARE(m_reader.asked().size() - before, 1);
    settle();
    QVERIFY(isNear(heard(), 0.5 * gainFor(-10.0)));
}

void EvenVolumeTest::streamsAreFetchedAndThrownAway()
{
    m_reader.set(QStringLiteral("song.m4a"), -6.0);
    Track song;
    song.title = QStringLiteral("Online");
    song.sourceKind = QStringLiteral("remote");
    song.sourceUrl = QStringLiteral("https://music.example.test/song");
    song.durationSeconds = 200.0;
    play(song);
    QTRY_VERIFY(isNear(heard(), 0.5 * gainFor(-6.0)));
    QCOMPARE(m_downloader->calls, 1);
    QVERIFY(QDir(m_downloader->lastFolder).isEmpty());
}

void EvenVolumeTest::nothingIsFetchedWhenDataCosts()
{
    m_mayFetch = false;
    Track song;
    song.title = QStringLiteral("Online");
    song.sourceKind = QStringLiteral("remote");
    song.sourceUrl = QStringLiteral("https://music.example.test/song");
    play(song);
    settle();
    QCOMPARE(m_downloader->calls, 0);
    QVERIFY(isNear(heard(), 0.5 * gainFor(-10.0)));
}

void EvenVolumeTest::stationsAndEpisodesAreNotMeasured()
{
    using lmp::core::addon::AddonSongKind;
    const auto broadcast = [](AddonSongKind kind) {
        Track track;
        track.title = QStringLiteral("On air");
        track.sourceKind = QStringLiteral("remote");
        track.sourceUrl =
            lmp::core::addon::addonSongSourceUrl({.addonId = QStringLiteral("a1"), .songId = QStringLiteral("x"), .kind = kind});
        return track;
    };
    const Track station = broadcast(AddonSongKind::Station);
    const Track episode = broadcast(AddonSongKind::Episode);
    m_finder->findFirstOf({station, episode});
    settle();
    QCOMPARE(m_fixture->resolver.calls, 0);

    // Talk is recorded more quietly than music.
    play(station);
    QVERIFY(isNear(heard(), 0.5 * gainFor(-10.0)));
    play(episode);
    QVERIFY(isNear(heard(), 0.5 * gainFor(-16.0)));
}

// The lookup then answers "cancelled" while the finder is taken apart.
void EvenVolumeTest::closingWhileASongIsMeasuredIsSafe()
{
    m_reader.set(QStringLiteral("Quiet.mp3"), -20.0);
    const Track measured = m_fixture->song(QStringLiteral("Quiet"));
    m_finder->findFirstOf({measured});
    QTRY_VERIFY(m_finder->loudnessOf(measured).has_value());

    m_fixture->resolver.deferred = true;
    m_finder->findFirstOf({m_fixture->song(QStringLiteral("Loud"))});
    QCOMPARE(m_fixture->resolver.calls, 2);
    m_evenVolume.reset();
    m_finder.reset();
    m_fixture->resolver.finish(0);
}

QTEST_GUILESS_MAIN(EvenVolumeTest)
#include "tst_even_volume.moc"
