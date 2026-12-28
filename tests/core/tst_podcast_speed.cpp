#include <QSignalSpy>
#include <QTest>

#include <memory>

#include "PlayerFixture.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/playback/PodcastSpeed.h"
#include "core/settings/SettingKeys.h"

using lmp::core::PlayerController;
using lmp::core::PodcastSpeed;
using lmp::core::Track;

class PodcastSpeedTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void onlyEpisodesHaveASpeed();
    void aNewSpeedIsHeardAtOnceAndKept();
    void anUnknownSpeedChangesNothing();

private:
    [[nodiscard]] Track episode() const;
    void play(const Track& track);

    std::unique_ptr<PlayerFixture> m_fixture;
    std::unique_ptr<PlayerController> m_player;
};

void PodcastSpeedTest::init()
{
    m_fixture = std::make_unique<PlayerFixture>();
    m_player = m_fixture->makeController();
}

void PodcastSpeedTest::cleanup()
{
    m_player.reset();
    m_fixture.reset();
}

Track PodcastSpeedTest::episode() const
{
    Track episode = m_fixture->song(QStringLiteral("Episode"));
    episode.sourceKind = QStringLiteral("remote");
    episode.filePath.clear();
    episode.origin = lmp::core::addon::AddonOrigin;
    episode.sourceUrl = lmp::core::addon::addonSongSourceUrl({.addonId = QStringLiteral("addon-1"),
                                                              .songId = QStringLiteral("e1"),
                                                              .kind = lmp::core::addon::AddonSongKind::Episode});
    return episode;
}

void PodcastSpeedTest::play(const Track& track)
{
    m_player->playTrack(track);
    settle();
}

void PodcastSpeedTest::onlyEpisodesHaveASpeed()
{
    PodcastSpeed speed(*m_player, m_fixture->settings);
    speed.setSpeed(1.5);
    QCOMPARE(m_fixture->audio.rate, 1.0);
    play(episode());
    QCOMPARE(m_fixture->audio.rate, 1.5);
    play(m_fixture->song(QStringLiteral("Song")));
    QCOMPARE(m_fixture->audio.rate, 1.0);
}

void PodcastSpeedTest::aNewSpeedIsHeardAtOnceAndKept()
{
    {
        PodcastSpeed speed(*m_player, m_fixture->settings);
        QSignalSpy changed(&speed, &PodcastSpeed::changed);
        play(episode());
        speed.setSpeed(1.2);
        QCOMPARE(m_fixture->audio.rate, 1.2);
        speed.setSpeed(1.2);
        QCOMPARE(changed.size(), 1);
    }
    const PodcastSpeed afterRestart(*m_player, m_fixture->settings);
    QCOMPARE(afterRestart.speed(), 1.2);
}

void PodcastSpeedTest::anUnknownSpeedChangesNothing()
{
    m_fixture->settings.setNumber(lmp::core::settings::keys::PodcastSpeed, 40.0);
    PodcastSpeed speed(*m_player, m_fixture->settings);
    QCOMPARE(speed.speed(), PodcastSpeed::Normal);
    speed.setSpeed(0.0);
    QCOMPARE(speed.speed(), PodcastSpeed::Normal);
}

QTEST_GUILESS_MAIN(PodcastSpeedTest)
#include "tst_podcast_speed.moc"
