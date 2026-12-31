#pragma once

#include <QList>
#include <QString>

#include <functional>

#include "core/model/Track.h"

namespace lmp::core::db {
class LibraryQueries;
class GroupQueries;
} // namespace lmp::core::db

namespace lmp::ui {

// What a search found: songs, and playlists whose name matches.
struct SearchHits {
    QList<core::Track> songs;
    QList<core::Track> playlists;
};

// Somewhere a search can look, such as the local library. A source
// answers through `done`, on the GUI thread, now or later; the caller drops
// answers that arrive for a search that is no longer current.
class SearchSource {
public:
    using Done = std::function<void(SearchHits)>;

    virtual ~SearchSource() = default;
    virtual void search(const QString& query, Done done) = 0;

protected:
    SearchSource() = default;
    SearchSource(const SearchSource&) = default;
    SearchSource& operator=(const SearchSource&) = default;
};

// The local library, as the current app searched it (RunHomeSearchNowAsync):
// up to 60 songs matching title, artist or album, newest first, including
// remote songs that live in the library; and the user's playlists whose name
// contains the query. Answers at once.
class LocalSearchSource final : public SearchSource {
public:
    static constexpr int SongLimit = 60;

    enum class Playlists {
        // The account's are left to its own search.
        OnThisPc,
        All,
    };

    // Both outlive this object.
    LocalSearchSource(core::db::LibraryQueries& library, core::db::GroupQueries& groups,
                      Playlists playlists = Playlists::OnThisPc);

    void search(const QString& query, Done done) override;

private:
    core::db::LibraryQueries& m_library;
    core::db::GroupQueries& m_groups;
    const Playlists m_playlists;
};

} // namespace lmp::ui
