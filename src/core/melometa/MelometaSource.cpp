#include "core/melometa/MelometaSource.h"

#include <chrono>

namespace lmp::core::melometa {

namespace {

// Wikimedia sets no fixed pace; this keeps to a few questions a second.
constexpr std::chrono::milliseconds kWikimediaInterval{250};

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
    , m_storedMusicBrainz(m_musicBrainz, dependencies.answersFolder + QStringLiteral("/musicbrainz"))
    , m_storedListenBrainz(m_listenBrainz, dependencies.answersFolder + QStringLiteral("/listenbrainz"))
    , m_storedWikimedia(m_wikimedia, dependencies.answersFolder + QStringLiteral("/wikimedia"))
    , m_client({.musicBrainz = m_storedMusicBrainz,
                .listenBrainz = m_storedListenBrainz,
                .wikimedia = m_storedWikimedia})
    , m_list(dependencies.songListFile)
    , m_dailyLists(dependencies.dailyListsFile, dependencies.homeCountry)
    , m_search(m_list, m_client)
    , m_pages(m_list, m_client, dependencies.languages)
    , m_similarSongs(m_list, m_client)
{
}

} // namespace lmp::core::melometa
