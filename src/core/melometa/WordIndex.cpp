#include "core/melometa/WordIndex.h"

#include "core/library/SameSong.h"

#include <QHash>
#include <QStringView>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <numeric>
#include <ranges>
#include <utility>

namespace lmp::core::melometa {

namespace {

// How much a word counts when it is not found exactly. These, and the
// weights below, are the ones the search test was passed with.
constexpr float kExact = 1.0F;
constexpr float kPrefix = 0.92F;
constexpr float kOneTypo = 0.75F;
constexpr float kTwoTypos = 0.6F;
constexpr double kLowestQuality = 0.6;

constexpr double kQualityWeight = 10;
constexpr double kCoverageWeight = 1.5;
constexpr double kListenersWeight = 0.8;

// Shorter words are too easily mistaken for each other.
constexpr qsizetype kShortestWordWithTypo = 4;
constexpr qsizetype kShortestWordWithTwoTypos = 7;
// Longer words are only matched exactly or by their beginning.
constexpr qsizetype kLongestWordWithTypo = 32;

// How many letters to change, add, drop or swap to turn one word into the
// other, or `most` + 1 when it takes more than `most`. Words up to
// kLongestWordWithTypo letters.
[[nodiscard]] int typosBetween(QStringView a, QStringView b, int most)
{
    using Row = std::array<int, kLongestWordWithTypo + 1>;
    Row beforePrevious{};
    Row previous{};
    Row current{};
    std::iota(previous.begin(), previous.end(), 0);

    for (qsizetype i = 1; i <= a.size(); ++i) {
        current[0] = static_cast<int>(i);
        int lowest = current[0];
        for (qsizetype j = 1; j <= b.size(); ++j) {
            const std::size_t at = static_cast<std::size_t>(j);
            const int replaced = previous[at - 1] + (a[i - 1] == b[j - 1] ? 0 : 1);
            current[at] = std::min({previous[at] + 1, current[at - 1] + 1, replaced});
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) {
                current[at] = std::min(current[at], beforePrevious[at - 2] + 1);
            }
            lowest = std::min(lowest, current[at]);
        }
        if (lowest > most) {
            return most + 1;
        }
        beforePrevious = previous;
        previous = current;
    }
    return std::min(previous[static_cast<std::size_t>(b.size())], most + 1);
}

} // namespace

QStringList searchWords(const QString& text)
{
    QString closedUp = text;
    closedUp.remove(QLatin1Char('\'')).remove(QChar(0x2019));
    return comparableText(closedUp).split(QLatin1Char(' '), Qt::SkipEmptyParts);
}

WordIndex::WordIndex(std::size_t count, const std::function<Entry(std::size_t)>& entryAt)
{
    struct Posting {
        quint32 word = 0;
        quint32 entry = 0;
    };
    // Words are numbered as they are first seen, then put in order.
    QHash<QString, quint32> numbers;
    std::vector<quint32> lastHolders;
    std::vector<Posting> postings;
    m_nameWordCounts.reserve(count);
    m_listeners.reserve(count);

    for (std::size_t at = 0; at < count; ++at) {
        const Entry entry = entryAt(at);
        const quint32 id = static_cast<quint32>(at);
        for (const QString& word : entry.nameWords + entry.otherWords) {
            const auto known = numbers.constFind(word);
            const bool isNew = known == numbers.constEnd();
            const quint32 number = isNew ? static_cast<quint32>(numbers.size()) : *known;
            if (isNew) {
                numbers.insert(word, number);
                lastHolders.push_back(id);
            } else if (std::exchange(lastHolders[number], id) == id) {
                continue;
            }
            postings.push_back({number, id});
        }
        m_nameWordCounts.push_back(static_cast<quint32>(entry.nameWords.size()));
        m_listeners.push_back(entry.listeners);
    }

    std::vector<QString> sorted(numbers.keyBegin(), numbers.keyEnd());
    std::sort(sorted.begin(), sorted.end());
    keepWords(sorted);

    std::vector<quint32> places(sorted.size());
    for (std::size_t place = 0; place < sorted.size(); ++place) {
        places[numbers.value(sorted[place])] = static_cast<quint32>(place);
    }

    // How many entries hold each word gives where its postings start; filling
    // them in entry order keeps every word's entries in order.
    m_starts.assign(sorted.size() + 1, 0);
    for (const Posting& posting : postings) {
        ++m_starts[places[posting.word] + 1];
    }
    std::partial_sum(m_starts.begin(), m_starts.end(), m_starts.begin());
    std::vector<quint32> next = m_starts;
    m_postings.resize(postings.size());
    for (const Posting& posting : postings) {
        m_postings[next[places[posting.word]]++] = posting.entry;
    }
}

void WordIndex::keepWords(const std::vector<QString>& sorted)
{
    qsizetype letterCount = 0;
    for (const QString& word : sorted) {
        letterCount += word.size();
    }

    m_letters.reserve(letterCount);
    m_wordStarts.reserve(sorted.size() + 1);
    for (const QString& word : sorted) {
        m_wordStarts.push_back(static_cast<quint32>(m_letters.size()));
        m_letters.append(word);
    }
    m_wordStarts.push_back(static_cast<quint32>(m_letters.size()));
}

QStringView WordIndex::wordAt(std::size_t word) const
{
    return QStringView(m_letters).sliced(m_wordStarts[word], m_wordStarts[word + 1] - m_wordStarts[word]);
}

std::vector<WordIndex::Match> WordIndex::search(const QString& query, std::size_t limit) const
{
    const QStringList words = searchWords(query);
    if (words.isEmpty() || m_listeners.empty()) {
        return {};
    }

    std::vector<float> total(m_listeners.size(), 0);
    std::vector<float> best(m_listeners.size(), 0);
    std::vector<quint32> found;
    std::vector<quint32> foundByWord;
    for (qsizetype at = 0; at < words.size(); ++at) {
        const bool stillTyping = at == words.size() - 1;
        foundByWord.clear();
        for (const Candidate& candidate : candidatesFor(words.at(at), stillTyping)) {
            for (quint32 posting = m_starts[candidate.word]; posting < m_starts[candidate.word + 1]; ++posting) {
                const quint32 entry = m_postings[posting];
                if (best[entry] == 0) {
                    foundByWord.push_back(entry);
                }
                best[entry] = std::max(best[entry], candidate.quality);
            }
        }
        for (const quint32 entry : foundByWord) {
            if (total[entry] == 0) {
                found.push_back(entry);
            }
            total[entry] += best[entry];
            best[entry] = 0;
        }
    }

    const double wordCount = static_cast<double>(words.size());
    std::vector<Match> matches;
    for (const quint32 entry : found) {
        const double quality = total[entry] / wordCount;
        // The tolerance keeps one word with two typos (0.6) in.
        if (quality < kLowestQuality - 1e-6) {
            continue;
        }
        const double nameWords = std::max<quint32>(1, m_nameWordCounts[entry]);
        const double coverage = std::min(1.0, wordCount / nameWords);
        const double score = quality * kQualityWeight + coverage * kCoverageWeight
            + std::log10(m_listeners[entry] + 1) * kListenersWeight;
        matches.push_back({entry, quality, score});
    }

    const auto better = [](const Match& a, const Match& b) {
        return a.score != b.score ? a.score > b.score : a.entry < b.entry;
    };
    const std::size_t kept = std::min(limit, matches.size());
    std::partial_sort(matches.begin(), matches.begin() + static_cast<std::ptrdiff_t>(kept), matches.end(), better);
    matches.resize(kept);
    return matches;
}

std::vector<WordIndex::Candidate> WordIndex::candidatesFor(const QString& word, bool stillTyping) const
{
    std::vector<Candidate> candidates;
    const auto allWords = std::views::iota(std::size_t{0}, wordCount());
    const auto first = std::ranges::lower_bound(allWords, QStringView(word), {},
                                                [this](std::size_t at) { return wordAt(at); });
    for (std::size_t at = static_cast<std::size_t>(first - allWords.begin()); at < wordCount(); ++at) {
        const bool exact = wordAt(at) == word;
        if (!exact && !(stillTyping && wordAt(at).startsWith(word))) {
            break;
        }
        candidates.push_back({at, exact ? kExact : kPrefix});
    }

    if (word.size() < kShortestWordWithTypo || word.size() > kLongestWordWithTypo) {
        return candidates;
    }
    const int mostTypos = word.size() < kShortestWordWithTwoTypos ? 1 : 2;
    for (std::size_t at = 0; at < wordCount(); ++at) {
        const QStringView known = wordAt(at);
        if (known.size() > kLongestWordWithTypo || std::abs(known.size() - word.size()) > mostTypos) {
            continue;
        }
        const int typos = typosBetween(word, known, mostTypos);
        if (typos >= 1 && typos <= mostTypos) {
            candidates.push_back({at, typos == 1 ? kOneTypo : kTwoTypos});
        }
    }
    return candidates;
}

} // namespace lmp::core::melometa
