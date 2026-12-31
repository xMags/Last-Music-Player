#include "ui/search/SearchSuggester.h"

#include <QSet>

#include <algorithm>
#include <utility>

#include "core/catalog/CatalogService.h"
#include "core/library/SameSong.h"
#include "ui/search/LibraryResults.h"
#include "ui/search/SearchSource.h"

namespace lmp::ui {

namespace {

using core::SearchEntry;
using core::catalog::Progress;

// How well something's name answers the words, best first.
enum class Fit {
    Exact,
    StartsWith,
    WordStartsWith,
    Contains,
    // Only the artist or the album matches.
    ByOthers,
};

[[nodiscard]] Fit fitOf(const QString& title, const QString& comparableWords)
{
    const QString name = core::comparableText(title);
    if (name == comparableWords) {
        return Fit::Exact;
    }
    if (name.startsWith(comparableWords)) {
        return Fit::StartsWith;
    }
    if (name.contains(QLatin1Char(' ') + comparableWords)) {
        return Fit::WordStartsWith;
    }
    return name.contains(comparableWords) ? Fit::Contains : Fit::ByOthers;
}

[[nodiscard]] QList<SearchEntry> entriesOf(const QList<core::catalog::CatalogItem>& items)
{
    QList<SearchEntry> entries;
    for (const core::catalog::CatalogItem& item : items) {
        entries.append(SearchEntry::ofItem(item));
    }
    return entries;
}

// Best first; of equals an artist comes before a song, a song before an album or playlist.
[[nodiscard]] QList<SearchEntry> rankedLibraryMatches(const SearchHits& hits, const QString& words)
{
    struct Match {
        SearchEntry entry;
        Fit fit;
    };
    const LibraryResults found = groupedLibraryResults(hits, words);
    const QString comparableWords = core::comparableText(words);
    QList<Match> matches;
    const auto addPages = [&matches, &comparableWords](const QList<CollectionCardModel::Card>& cards) {
        for (const CollectionCardModel::Card& card : cards) {
            matches.append({SearchEntry::ofPage(pageOf(card)), fitOf(card.title, comparableWords)});
        }
    };
    addPages(found.artists);
    for (const core::Track& song : found.songs) {
        matches.append({SearchEntry::ofSong(song), fitOf(song.title, comparableWords)});
    }
    addPages(found.albums);
    addPages(found.playlists);

    std::ranges::stable_sort(matches, {}, &Match::fit);
    QList<SearchEntry> ranked;
    for (const Match& match : matches.mid(0, SearchSuggester::MatchesShown)) {
        ranked.append(match.entry);
    }
    return ranked;
}

// The same thing found in two places: a song has another id in each.
[[nodiscard]] QString nameOf(const SearchEntry& entry)
{
    switch (entry.kind) {
    case SearchEntry::Kind::Song:
        return QStringLiteral("song:") + core::songNameKey(entry.song.title, entry.song.artist);
    case SearchEntry::Kind::Online:
        return core::catalog::resourceTypeName(entry.item.type) + QLatin1Char(':')
            + core::comparableText(entry.item.title);
    case SearchEntry::Kind::Library:
        return entry.page.kind + QLatin1Char(':') + core::comparableText(entry.page.title);
    case SearchEntry::Kind::Words:
        break;
    }
    return entry.key();
}

[[nodiscard]] bool isLink(const QString& words)
{
    return words.startsWith(QLatin1StringView("https://"), Qt::CaseInsensitive)
        || words.startsWith(QLatin1StringView("http://"), Qt::CaseInsensitive);
}

[[nodiscard]] bool isWaitingFor(const core::catalog::OnlineResults& results)
{
    return results.songs == Progress::Waiting || results.artists == Progress::Waiting
        || results.albums == Progress::Waiting;
}

[[nodiscard]] bool isAsked(const std::function<bool()>& isInUse)
{
    return isInUse && isInUse();
}

} // namespace

SearchSuggester::SearchSuggester(Parts parts, QObject* parent)
    : QObject(parent)
    , m_parts(std::move(parts))
{
}

bool SearchSuggester::canLookOnline() const
{
    return isAsked(m_parts.usesAccount) || isAsked(m_parts.usesAddons) || isAsked(m_parts.usesServer);
}

void SearchSuggester::look(const QString& words, Place place, OnAnswer onAnswer)
{
    cancel();
    m_onAnswer = std::move(onAnswer);
    m_parts.library.search(words, [this, question = m_question, words, place](const SearchHits& hits) {
        if (question != m_question) {
            return;
        }
        const QList<SearchEntry> matches = rankedLibraryMatches(hits, words);
        if (place == Place::Library || !canLookOnline()) {
            answer({.searches = {}, .matches = matches});
            return;
        }
        takeLibrary(words, matches);
    });
}

void SearchSuggester::cancel()
{
    ++m_question;
    m_onAnswer = {};
    m_libraryMatches.clear();
    if (m_parts.addonSearch != nullptr) {
        m_parts.addonSearch->cancel();
    }
}

void SearchSuggester::takeLibrary(const QString& words, const QList<SearchEntry>& matches)
{
    m_libraryMatches = matches;
    if (isAsked(m_parts.usesAccount)) {
        // The account's library is among what its own search finds.
        if (isLink(words)) {
            searchAccount(words);
        } else {
            askAccount(words);
        }
    } else if (isAsked(m_parts.usesAddons)) {
        askAddons(words);
    } else {
        askServer(words);
    }
}

void SearchSuggester::askAccount(const QString& words)
{
    m_parts.catalog->suggestions(words).then(
        this, [this, question = m_question, words](const core::Result<core::catalog::SearchSuggestions>& found) {
            if (question != m_question) {
                return;
            }
            if (!found || found.value().matches.isEmpty()) {
                searchAccount(words);
                return;
            }
            answer({.searches = found.value().searches, .matches = entriesOf(found.value().matches)});
        });
}

void SearchSuggester::searchAccount(const QString& words)
{
    m_parts.catalog->searchAll(words).then(
        this, [this, question = m_question](const core::Result<core::catalog::SearchAll>& found) {
            if (question != m_question) {
                return;
            }
            if (found) {
                answer({.searches = {}, .matches = entriesOf(core::catalog::bestMatches(found.value()))});
            } else {
                answerAfterLibrary({}, false, true);
            }
        });
}

void SearchSuggester::askAddons(const QString& words)
{
    // Its answers end with cancel().
    m_parts.addonSearch->start(words, [this](const core::catalog::OnlineResults& results) {
        const bool hasFailed = results.songs == Progress::Failed && results.artists == Progress::Failed;
        answerAfterLibrary(entriesOf(core::catalog::bestMatches(results.found)), isWaitingFor(results), hasFailed);
    });
}

void SearchSuggester::askServer(const QString& words)
{
    answerAfterLibrary({}, true, false);
    m_parts.serverSongs(words).then(
        this, [this, question = m_question](const core::Result<QList<core::Track>>& found) {
            if (question != m_question) {
                return;
            }
            QList<SearchEntry> songs;
            for (const core::Track& song : found ? found.value() : QList<core::Track>()) {
                songs.append(SearchEntry::ofSong(song));
            }
            answerAfterLibrary(songs, false, !found);
        });
}

void SearchSuggester::answerAfterLibrary(const QList<SearchEntry>& found, bool isWaiting, bool hasFailed)
{
    const qsizetype own = found.isEmpty() ? MatchesShown : LibraryFirst;
    QList<SearchEntry> matches = m_libraryMatches.mid(0, own) + found;
    QSet<QString> seen;
    matches.removeIf([&seen](const SearchEntry& entry) {
        const QString name = nameOf(entry);
        const bool isRepeat = seen.contains(name);
        seen.insert(name);
        return isRepeat;
    });
    answer({.searches = {},
            .matches = matches,
            .isWaiting = isWaiting,
            .hasFailed = hasFailed && matches.isEmpty()});
}

void SearchSuggester::answer(Answer answer)
{
    answer.searches = answer.searches.mid(0, SearchesShown);
    answer.matches = answer.matches.mid(0, MatchesShown);
    // A copy: the callback may ask the next question.
    const OnAnswer onAnswer = m_onAnswer;
    if (onAnswer) {
        onAnswer(answer);
    }
}

} // namespace lmp::ui
