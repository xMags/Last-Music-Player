#pragma once

#include <QLatin1StringView>

// What a row of Home is about, as addons and account servers say it. The app
// has a section of its own for each: it names the section, draws it and
// decides where it stands, whoever fills it.
namespace lmp::core::home::categories {

inline constexpr QLatin1StringView NewSongs{"new-songs"};
inline constexpr QLatin1StringView NewReleases{"new-releases"};
// Playlists.
inline constexpr QLatin1StringView BiggestHits{"biggest-hits"};
inline constexpr QLatin1StringView PopularArtists{"popular-artists"};
inline constexpr QLatin1StringView TopSongs{"top-songs"};
inline constexpr QLatin1StringView PopularAlbums{"popular-albums"};
// Playlists, each the chart of one genre or language and named after it.
inline constexpr QLatin1StringView GenreCharts{"genre-charts"};
inline constexpr QLatin1StringView Countries{"countries"};

// Addons have calls of their own for these; a server sends them as rows.
inline constexpr QLatin1StringView Moods{"moods"};
inline constexpr QLatin1StringView Genres{"genres"};
inline constexpr QLatin1StringView Decades{"decades"};
inline constexpr QLatin1StringView Podcasts{"podcasts"};
inline constexpr QLatin1StringView Stations{"stations"};

// Chosen for this listener. A server may have several, with titles of their
// own.
inline constexpr QLatin1StringView ForYou{"for-you"};

} // namespace lmp::core::home::categories

namespace lmp::core::home {

// How many rows of its own, which fit no category, an addon gets on Home:
// they must not crowd out the app's sections.
inline constexpr int MaxOwnRows = 6;

} // namespace lmp::core::home
