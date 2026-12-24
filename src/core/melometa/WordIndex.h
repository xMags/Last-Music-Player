#pragma once

#include <QString>
#include <QStringList>
#include <QtGlobal>

#include <cstddef>
#include <vector>

namespace lmp::core::melometa {

// The words a text is found by: accents and case dropped, apostrophes closed
// up ("don't" is "dont"), everything else that is not a letter or a number a
// gap between words. Works for any script.
[[nodiscard]] QStringList searchWords(const QString& text);

// Finds short texts (song, artist and album names) by their words, forgiving
// typos and a last word that is still being typed. Built once, then only
// read: safe to search from several threads.
class WordIndex {
public:
    struct Entry {
        // The words of the name itself, then of whoever made it.
        QStringList nameWords;
        QStringList otherWords;
        // How many people listen to it: lifts well-known entries.
        int listeners = 0;
    };

    struct Match {
        // The entry's position in the list the index was built from.
        std::size_t entry = 0;
        // How well the query's words were found: 1 is every word exactly.
        double quality = 0;
        // What the results are ordered by.
        double score = 0;
    };

    WordIndex() = default;
    explicit WordIndex(const std::vector<Entry>& entries);

    // The best matches, best first. Entries that miss too many of the
    // query's words are left out.
    [[nodiscard]] std::vector<Match> search(const QString& query, std::size_t limit) const;

private:
    struct Candidate {
        std::size_t word = 0;
        float quality = 0;
    };

    [[nodiscard]] std::vector<Candidate> candidatesFor(const QString& word, bool stillTyping) const;

    // Every distinct word, sorted.
    std::vector<QString> m_words;
    // The entries holding word w are m_postings[m_starts[w] .. m_starts[w + 1]].
    std::vector<quint32> m_starts;
    std::vector<quint32> m_postings;
    std::vector<quint32> m_nameWordCounts;
    std::vector<int> m_listeners;
};

} // namespace lmp::core::melometa
