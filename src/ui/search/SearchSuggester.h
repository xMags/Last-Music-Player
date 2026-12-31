#pragma once

#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>

#include <functional>

#include "core/async/Result.h"
#include "core/catalog/OnlineSearch.h"
#include "core/catalog/SearchSuggestions.h"
#include "core/library/SearchEntry.h"
#include "core/model/Track.h"

namespace lmp::core::catalog {
class CatalogService;
}

namespace lmp::ui {

class SearchSource;

// Finds what the search box lists while somebody types: a few searches they may mean, and
// the best matches. The source in use is asked, or only the library.
//
// GUI thread only.
class SearchSuggester final : public QObject {
    Q_OBJECT

public:
    enum class Place {
        Everywhere,
        Library,
    };

    struct Answer {
        QList<core::catalog::SuggestedSearch> searches;
        // Best first.
        QList<core::SearchEntry> matches;
        // More may follow.
        bool isWaiting = false;
        // Nobody could be asked, and the library has nothing.
        bool hasFailed = false;
    };
    using OnAnswer = std::function<void(const Answer&)>;

    struct Parts {
        // The library's, with every playlist in it.
        SearchSource& library;
        // The account's, used while `usesAccount` says so.
        core::catalog::CatalogService* catalog = nullptr;
        std::function<bool()> usesAccount = {};
        // The addons', one of its own, used while `usesAddons` says so.
        core::catalog::OnlineSearch* addonSearch = nullptr;
        std::function<bool()> usesAddons = {};
        // The songs of a chosen server without a catalogue, while `usesServer` says so.
        std::function<QFuture<core::Result<QList<core::Track>>>(const QString&)> serverSongs = {};
        std::function<bool()> usesServer = {};
    };

    static constexpr qsizetype MatchesShown = 7;
    static constexpr qsizetype SearchesShown = 3;
    // How many of the library's come before what the addons or a server find.
    static constexpr qsizetype LibraryFirst = 3;

    // Everything in `parts` outlives this.
    explicit SearchSuggester(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] bool canLookOnline() const;
    // In place of the last question, whose callback is never called again. `onAnswer` may be
    // called before this returns, and more than once.
    void look(const QString& words, Place place, OnAnswer onAnswer);
    void cancel();

private:
    void askAccount(const QString& words);
    void searchAccount(const QString& words);
    void askAddons(const QString& words);
    void askServer(const QString& words);
    void takeLibrary(const QString& words, const QList<core::SearchEntry>& matches);
    // The library's first ones, then these.
    void answerAfterLibrary(const QList<core::SearchEntry>& found, bool isWaiting, bool hasFailed);
    void answer(Answer answer);

    Parts m_parts;
    OnAnswer m_onAnswer;
    QList<core::SearchEntry> m_libraryMatches;
    // Counts questions; an answer to an older one is dropped.
    quint64 m_question = 0;
};

} // namespace lmp::ui
