#include "ui/library/SystemPlaylists.h"

#include <QCoreApplication>

namespace lmp::ui {

namespace {

// Enough to shuffle for days, and still what came last in a large library.
constexpr int NewSongsLimit = 1000;

core::db::TrackQuery queryFor(const char* filter, const char* sort)
{
    core::db::TrackQuery query;
    query.filter = QString::fromLatin1(filter);
    query.sort = QString::fromLatin1(sort);
    return query;
}

core::db::TrackQuery newestSongs()
{
    core::db::TrackQuery query = queryFor("All", "DateAdded");
    query.newest = NewSongsLimit;
    return query;
}

struct PlaylistTexts {
    Q_DECLARE_TR_FUNCTIONS(SystemPlaylists)
};

} // namespace

const QList<SystemPlaylist>& systemPlaylists()
{
    static const QList<SystemPlaylist> playlists{
        {QStringLiteral("smart-liked"), PlaylistTexts::tr("Liked Songs"), PlaylistTexts::tr("Everything you have liked"),
         QStringLiteral("liked-songs"), queryFor("Liked", "DateAdded")},
        {QStringLiteral("smart-most"), PlaylistTexts::tr("Most Played"), PlaylistTexts::tr("Your most-played tracks"),
         QStringLiteral("most-played"), queryFor("Most", "MostPlayed")},
        {QStringLiteral("smart-recent"), PlaylistTexts::tr("New Songs"), PlaylistTexts::tr("Your newest library additions"),
         QStringLiteral("recently-added"), newestSongs()},
    };
    return playlists;
}

std::optional<SystemPlaylist> systemPlaylist(const QString& key)
{
    for (const SystemPlaylist& playlist : systemPlaylists()) {
        if (playlist.key == key) {
            return playlist;
        }
    }
    return std::nullopt;
}

} // namespace lmp::ui
