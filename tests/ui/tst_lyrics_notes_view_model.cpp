#include <QFuture>
#include <QObject>
#include <QPromise>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>

#include <memory>
#include <optional>

#include "../core/PlayerFixture.h"
#include "core/lyrics/LyricsService.h"
#include "core/settings/SettingsStore.h"
#include "ui/player/LyricsNotesViewModel.h"
#include "ui/player/LyricsViewModel.h"

using lmp::core::Track;
using lmp::core::lyrics::LyricsResult;
using lmp::ui::LyricsNotesViewModel;
using lmp::ui::LyricsViewModel;

namespace {

const QString kHindi = QStringLiteral("मेरे घर");

[[nodiscard]] LyricsResult timed(const QStringList& lines)
{
    LyricsResult result;
    result.found = true;
    result.plain = lines.join(QLatin1Char('\n'));
    for (const QString& line : lines) {
        result.synced.append({.timeMs = result.synced.size() * 1000, .text = line});
    }
    return result;
}

} // namespace

// Who wrote the song, and how its lines are said, beside the lyrics on show.
class LyricsNotesViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void nobodyIsAskedWhileTheLyricsAreHidden();
    void namesTheWritersOfTheSongPlaying();
    void anAnswerForThePreviousSongIsDropped();
    void aSongWithoutLyricsHasNoNotes();
    void linesAreSaidOnlyWhenWanted();
    void untimedLyricsAreSaidLineByLine();
    void latinLyricsNeedNoPronunciation();

private:
    void play(const QString& name);
    [[nodiscard]] std::unique_ptr<LyricsNotesViewModel> makeNotes();

    std::unique_ptr<PlayerFixture> m_fixture;
    std::unique_ptr<lmp::core::PlayerController> m_player;
    std::unique_ptr<lmp::core::lyrics::LyricsService> m_service;
    std::unique_ptr<LyricsViewModel> m_lyrics;
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<lmp::core::SettingsStore> m_settings;
    LyricsResult m_words;
    QStringList m_asked;
    std::vector<std::shared_ptr<QPromise<LyricsNotesViewModel::Writers>>> m_answers;
};

void LyricsNotesViewModelTest::init()
{
    m_fixture = std::make_unique<PlayerFixture>();
    QVERIFY(m_fixture->ok());
    m_player = m_fixture->makeController();
    m_service = std::make_unique<lmp::core::lyrics::LyricsService>(
        [](const lmp::core::lyrics::LyricsQuery&) {
            return QtFuture::makeReadyValueFuture(lmp::core::Result<LyricsResult>(LyricsResult{}));
        },
        []() { return QString(); });
    m_words = timed({QStringLiteral("Hello")});
    m_lyrics = std::make_unique<LyricsViewModel>(*m_player, *m_service, [this](const Track&) {
        return QtFuture::makeReadyValueFuture(std::optional<LyricsResult>(m_words));
    });
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<lmp::core::SettingsStore>(m_folder->filePath(QStringLiteral("Settings.json")));
    m_asked.clear();
    m_answers.clear();
}

void LyricsNotesViewModelTest::cleanup()
{
    m_settings.reset();
    m_folder.reset();
    m_lyrics.reset();
    m_service.reset();
    m_player.reset();
    m_fixture.reset();
}

void LyricsNotesViewModelTest::play(const QString& name)
{
    const QList<Track> songs = m_fixture->songs({name});
    m_player->playInContext(songs.first(), songs);
    settle();
}

std::unique_ptr<LyricsNotesViewModel> LyricsNotesViewModelTest::makeNotes()
{
    return std::make_unique<LyricsNotesViewModel>(LyricsNotesViewModel::Parts{
        .player = *m_player,
        .lyrics = *m_lyrics,
        .settings = *m_settings,
        .pronunciation = lmp::core::lyrics::Pronunciation(),
        .findWriters = [this](const Track& track) {
            m_asked.append(track.title);
            auto answer = std::make_shared<QPromise<LyricsNotesViewModel::Writers>>();
            answer->start();
            m_answers.push_back(answer);
            return answer->future();
        }});
}

void LyricsNotesViewModelTest::nobodyIsAskedWhileTheLyricsAreHidden()
{
    const auto notes = makeNotes();
    play(QStringLiteral("One"));
    QTRY_COMPARE(m_lyrics->state(), QStringLiteral("synced"));
    QVERIFY(m_asked.isEmpty());
    notes->setShown(true);
    QCOMPARE(m_asked, QStringList({"One"}));
    // Looked at again: the same song is asked about once.
    notes->setShown(false);
    notes->setShown(true);
    QCOMPARE(m_asked.size(), 1);
}

void LyricsNotesViewModelTest::namesTheWritersOfTheSongPlaying()
{
    const auto notes = makeNotes();
    notes->setShown(true);
    play(QStringLiteral("One"));
    QTRY_COMPARE(m_answers.size(), std::size_t(1));
    QCOMPARE(notes->writers(), QString());
    m_answers.front()->addResult(QStringList({"Ana Lune", "Tomas Reed"}));
    m_answers.front()->finish();
    QTRY_COMPARE(notes->writers(), QStringLiteral("Ana Lune, Tomas Reed"));

    // They go with their song.
    play(QStringLiteral("Two"));
    QCOMPARE(notes->writers(), QString());
}

void LyricsNotesViewModelTest::anAnswerForThePreviousSongIsDropped()
{
    const auto notes = makeNotes();
    notes->setShown(true);
    play(QStringLiteral("One"));
    QTRY_COMPARE(m_answers.size(), std::size_t(1));
    play(QStringLiteral("Two"));
    QTRY_COMPARE(m_answers.size(), std::size_t(2));
    m_answers.front()->addResult(QStringList({"Ana Lune"}));
    m_answers.front()->finish();
    settle();
    QCOMPARE(notes->writers(), QString());
}

void LyricsNotesViewModelTest::aSongWithoutLyricsHasNoNotes()
{
    m_words = {};
    const auto notes = makeNotes();
    notes->setShown(true);
    play(QStringLiteral("One"));
    QTRY_VERIFY(m_lyrics->state() != QLatin1StringView("loading"));
    QVERIFY(m_asked.isEmpty());
    QVERIFY(!notes->canPronounce());
}

void LyricsNotesViewModelTest::linesAreSaidOnlyWhenWanted()
{
    m_words = timed({kHindi, QStringLiteral("Hello")});
    {
        const auto notes = makeNotes();
        notes->setShown(true);
        play(QStringLiteral("One"));
        QTRY_VERIFY(notes->canPronounce());
        QVERIFY(!notes->pronounces());
        QVERIFY(notes->spokenLines().isEmpty());

        notes->prepareMenu();
        QCOMPARE(notes->menu()->items().constFirst().iconName, QString());
        notes->choose(notes->menu()->idAt(0));
        QVERIFY(notes->pronounces());
        // A line that needs no help has none.
        QTRY_COMPARE(notes->spokenLines(), QStringList({"Mere ghar", ""}));
        notes->prepareMenu();
        QCOMPARE(notes->menu()->items().constFirst().iconName, QStringLiteral("check"));
    }
    // The choice is kept for the next run.
    const auto notes = makeNotes();
    notes->setShown(true);
    QTRY_COMPARE(notes->spokenLines(), QStringList({"Mere ghar", ""}));
    notes->choose(QStringLiteral("pronunciation"));
    QVERIFY(notes->spokenLines().isEmpty());
}

void LyricsNotesViewModelTest::untimedLyricsAreSaidLineByLine()
{
    m_words = timed({kHindi, kHindi});
    m_words.synced.clear();
    const auto notes = makeNotes();
    notes->setShown(true);
    notes->choose(QStringLiteral("pronunciation"));
    play(QStringLiteral("One"));
    QTRY_COMPARE(notes->spokenLines(), QStringList({"Mere ghar", "Mere ghar"}));
    QCOMPARE(notes->lines(), QStringList({kHindi, kHindi}));
}

void LyricsNotesViewModelTest::latinLyricsNeedNoPronunciation()
{
    const auto notes = makeNotes();
    notes->setShown(true);
    notes->choose(QStringLiteral("pronunciation"));
    play(QStringLiteral("One"));
    QTRY_COMPARE(notes->lines(), QStringList({"Hello"}));
    QVERIFY(!notes->canPronounce());
    QVERIFY(!notes->pronounces());
}

QTEST_GUILESS_MAIN(LyricsNotesViewModelTest)
#include "tst_lyrics_notes_view_model.moc"
