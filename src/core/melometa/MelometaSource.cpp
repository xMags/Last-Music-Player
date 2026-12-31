#include "core/melometa/MelometaSource.h"

#include <chrono>

namespace lmp::core::melometa {

namespace {

// Wikimedia sets no fixed pace; this keeps to a few questions a second.
constexpr std::chrono::milliseconds kWikimediaInterval{250};
// LRCLIB asks for 200 to 500 ms between questions.
constexpr std::chrono::milliseconds kLrclibInterval{400};
constexpr std::chrono::milliseconds kTypingOnlineDelay{1000};
// One search answer can take half a megabyte.
constexpr qint64 kLrclibBudgetBytes = 24LL * 1024 * 1024;

} // namespace

QStringList wikipediaLanguages(const QString& localeName)
{
    QStringList languages;
    const QString own = localeName.section(QLatin1Char('_'), 0, 0).toLower();
    if (isWikipediaLanguage(own)) {
        languages.append(own);
    }
    const QString english = QStringLiteral("en");
    if (!languages.contains(english)) {
        languages.append(english);
    }
    return languages;
}

MelometaSource::MelometaSource(const Dependencies& dependencies)
    : m_musicBrainz({.transport = dependencies.transport,
                     .clock = dependencies.clock,
                     .userAgent = dependencies.userAgent})
    , m_listenBrainz({.transport = dependencies.transport,
                      .clock = dependencies.clock,
                      .userAgent = dependencies.userAgent})
    , m_wikimedia({.transport = dependencies.transport,
                   .clock = dependencies.clock,
                   .userAgent = dependencies.userAgent,
                   .interval = kWikimediaInterval})
    , m_lrclib({.transport = dependencies.transport,
                .clock = dependencies.clock,
                .userAgent = dependencies.userAgent,
                .interval = kLrclibInterval})
    , m_storedMusicBrainz(m_musicBrainz, dependencies.answersFolder + QStringLiteral("/musicbrainz"), {})
    , m_storedListenBrainz(m_listenBrainz, dependencies.answersFolder + QStringLiteral("/listenbrainz"), {})
    , m_storedWikimedia(m_wikimedia, dependencies.answersFolder + QStringLiteral("/wikimedia"), {})
    , m_storedLrclib(m_lrclib, dependencies.answersFolder + QStringLiteral("/lrclib"),
                     {.budgetBytes = kLrclibBudgetBytes})
    , m_client({.musicBrainz = m_storedMusicBrainz,
                .listenBrainz = m_storedListenBrainz,
                .wikimedia = m_storedWikimedia,
                .lrclib = m_storedLrclib})
    , m_list(dependencies.songListFile)
    , m_dailyLists(dependencies.dailyListsFile, dependencies.homeCountry)
    , m_search(m_list, m_client)
    , m_typingSearch(m_list, m_client, kTypingOnlineDelay)
    , m_pages(m_list, m_client, dependencies.languages)
    , m_similarSongs(m_list, m_client)
    , m_lyrics(m_client)
    , m_songwriters(m_client)
    , m_albums(m_list, m_client)
{
}

} // namespace lmp::core::melometa
