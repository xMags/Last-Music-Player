#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTest>

#include <memory>
#include <optional>

#include "../core/PlayerFixture.h"
#include "core/lyrics/LyricsService.h"
#include "ui/player/LyricsViewModel.h"

using lmp::core::PlayerController;
using lmp::core::Track;
using lmp::core::lyrics::LyricsResult;
using lmp::core::lyrics::LyricsService;
using lmp::ui::LyricsViewModel;

// The lyrics a song shows when nothing can be asked online: in Offline mode
// a song without saved lyrics has none ("missing"), while a source that
// would ask online still asks for an account or key ("unavailable").
class LyricsViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void offlineSourceShowsNoLyricsWithoutSavedOnes();
    void onlineSourceWithoutAccountAsksForOne();
    void savedLyricsShowInOfflineMode();
    void withoutSavedLyricsOfflineSourceStillShowsNoLyrics();

private:
    [[nodiscard]] std::unique_ptr<LyricsViewModel> makeViewModel(std::optional<LyricsResult> saved, bool fetchesOnline,
                                                                 bool withSaved = true);
    void play(const QString& name);

    std::unique_ptr<PlayerFixture> m_fixture;
    std::unique_ptr<PlayerController> m_player;
    // No account or key: the service has nothing to ask in.
    std::unique_ptr<LyricsService> m_service;
    int m_fetches = 0;
};

void LyricsViewModelTest::init()
{
    m_fixture = std::make_unique<PlayerFixture>();
    QVERIFY(m_fixture->ok());
    m_player = m_fixture->makeController();
    m_fetches = 0;
    m_service = std::make_unique<LyricsService>(
        [this](const lmp::core::lyrics::LyricsQuery&) {
            ++m_fetches;
            return QtFuture::makeReadyValueFuture(lmp::core::Result<QByteArray>(
                lmp::core::Failure::of(lmp::core::FailureKind::NotAvailable, QStringLiteral("no scope"))));
        },
        []() { return QString(); });
}

void LyricsViewModelTest::cleanup()
{
    m_service.reset();
    m_player.reset();
    m_fixture.reset();
}

std::unique_ptr<LyricsViewModel> LyricsViewModelTest::makeViewModel(std::optional<LyricsResult> saved,
                                                                    bool fetchesOnline, bool withSaved)
{
    LyricsViewModel::SavedLyrics savedLyrics;
    if (withSaved) {
        savedLyrics = [saved](const Track&) { return QtFuture::makeReadyValueFuture(saved); };
    }
    return std::make_unique<LyricsViewModel>(*m_player, *m_service, std::move(savedLyrics),
                                             [fetchesOnline]() { return fetchesOnline; });
}

void LyricsViewModelTest::play(const QString& name)
{
    const QList<Track> songs = m_fixture->songs({name});
    m_player->playInContext(songs.first(), songs);
    settle();
}

void LyricsViewModelTest::offlineSourceShowsNoLyricsWithoutSavedOnes()
{
    const auto lyrics = makeViewModel(std::nullopt, false);
    play(QStringLiteral("Quiet"));
    QTRY_COMPARE(lyrics->state(), QStringLiteral("missing"));
    QCOMPARE(lyrics->songTitle(), QStringLiteral("Quiet"));
    QCOMPARE(m_fetches, 0);
}

void LyricsViewModelTest::onlineSourceWithoutAccountAsksForOne()
{
    const auto lyrics = makeViewModel(std::nullopt, true);
    play(QStringLiteral("Quiet"));
    QTRY_COMPARE(lyrics->state(), QStringLiteral("unavailable"));
    QCOMPARE(m_fetches, 0);
}

void LyricsViewModelTest::savedLyricsShowInOfflineMode()
{
    LyricsResult saved;
    saved.found = true;
    saved.source = QStringLiteral("saved");
    saved.plain = QStringLiteral("First line\nSecond line");
    const auto lyrics = makeViewModel(saved, false);
    play(QStringLiteral("Sung"));
    QTRY_COMPARE(lyrics->state(), QStringLiteral("plain"));
    QCOMPARE(lyrics->plain(), saved.plain);
}

void LyricsViewModelTest::withoutSavedLyricsOfflineSourceStillShowsNoLyrics()
{
    // No saved-lyrics reader at all: decided at once, with no wait.
    const auto lyrics = makeViewModel(std::nullopt, false, false);
    play(QStringLiteral("Quiet"));
    QCOMPARE(lyrics->state(), QStringLiteral("missing"));
}

QTEST_GUILESS_MAIN(LyricsViewModelTest)
#include "tst_lyrics_view_model.moc"
