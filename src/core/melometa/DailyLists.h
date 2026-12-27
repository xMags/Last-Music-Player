#pragma once

#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"

#include <QByteArray>
#include <QDateTime>
#include <QFuture>
#include <QLatin1StringView>
#include <QList>
#include <QString>
#include <QStringList>
#include <QThreadPool>
#include <QtGlobal>

#include <functional>
#include <optional>

namespace lmp::core::melometa {

// What Home shows of the world's music, made anew each day. Every shelf's id
// is unique: the ones below, "genre-<name>" for the genres and
// "decade-<year>s" for the decades.
struct DailyLists {
    static constexpr QLatin1StringView NewSongs{"new-songs"};
    static constexpr QLatin1StringView NewReleases{"new-releases"};
    static constexpr QLatin1StringView BiggestHits{"biggest-hits"};
    static constexpr QLatin1StringView PopularArtists{"popular-artists"};
    static constexpr QLatin1StringView TopSongs{"top-songs"};
    static constexpr QLatin1StringView PopularAlbums{"popular-albums"};
    static constexpr QLatin1StringView GenreCharts{"genre-charts"};

    // A country with lists of its own, and who leads its popular artists.
    struct Country {
        // Lowercase.
        QString code;
        QList<catalog::CatalogItem> artists;
        // The playlist that stands for its page, when an account server has
        // the country; the app's own page opens otherwise.
        QString playlistId = {};
    };

    catalog::Shelf newReleases;
    catalog::Shelf popularArtists;
    // Each artist's most listened-to song only.
    catalog::Shelf topSongs;
    // Melometa's are the whole world's, whichever country the first three are of.
    catalog::Shelf popularAlbums;
    // Only addons have the rest up to the moods.
    catalog::Shelf newSongs;
    catalog::Shelf biggestHits;
    catalog::Shelf genreCharts;
    QList<catalog::Shelf> moods;
    QList<catalog::Shelf> genres;
    QList<catalog::Shelf> decades;
    // The best known first: the ones Home has room for lead.
    QList<Country> countries;
    // The country whose artists the first three hold; empty for the world's.
    QString country;

    // Lists that hold nothing yet, with the names the app gives them.
    [[nodiscard]] static DailyLists named();
    // Every list that addons and servers fill by its category, which is its id.
    [[nodiscard]] QList<catalog::Shelf*> byCategory();

    [[nodiscard]] QStringList countryCodes() const;

    [[nodiscard]] std::optional<catalog::Shelf> shelf(const QString& id) const;
};

// Reads the file the lists come in:
//   {"format": 1,
//    "newReleases": [{"id", "title", "artist", "date", "kind", "coverRelease", "cover"}],
//    "artists": [{"id", "name"}],
//    "topSongs": [song],
//    "genres": [{"id": "hip-hop", "name": "Hip-hop", "songs": [song]}],
//    "albums": [{"id", "title", "artist", "coverRelease", "cover"}],
//    "decades": [{"id": "1980s", "name": "80s", "songs": [song]}],
//    "countries": [{"code": "br", "artists": [{"id", "name"}]}]}
//   song: {"id", "title", "artistId", "artist", "releaseId", "album", "coverRelease", "cover"}
// Ids are MusicBrainz ids (a release's is its release group); "cover" is a
// picture's Cover Art Archive number. An entry without an id or a title is
// left out; a file without any entry is a failure.
[[nodiscard]] Result<DailyLists> parseDailyLists(const QByteArray& payload);

// Where one country's lists are, beside the world's: "daily-in.json".
[[nodiscard]] QString countryListsPath(const QString& dailyLists, const QString& country);

// Where Home and its pages take the lists from. Futures may finish on another
// thread: continue them with a context object.
class DailyListsSource {
public:
    virtual ~DailyListsSource() = default;

    // Home's: those of the listener's country, or the world's for each list
    // the country has none of.
    [[nodiscard]] virtual QFuture<Result<DailyLists>> load() = 0;
    // One country's, by its code; empty for the whole world.
    // DailyLists::country says whose they are.
    [[nodiscard]] virtual QFuture<Result<DailyLists>> load(const QString& country) = 0;

protected:
    DailyListsSource() = default;
    DailyListsSource(const DailyListsSource&) = default;
    DailyListsSource& operator=(const DailyListsSource&) = default;
};

// The lists on this PC: the world's in one file ("daily.json") and those of
// each country it names in another beside it ("daily-in.json", the first three
// lists in the same form). load() and the destructor are the GUI thread's; the
// files are read on this object's one worker thread, again only when they were
// replaced. Futures finish there: continue them with a context object.
class DailyListsStore final : public DailyListsSource {
public:
    static constexpr qint64 MaxFileBytes = 4LL * 1024 * 1024;

    // `wantedCountry` is asked at each load(); empty for the whole world.
    explicit DailyListsStore(QString filePath, std::function<QString()> wantedCountry = {});
    ~DailyListsStore() override;

    DailyListsStore(const DailyListsStore&) = delete;
    DailyListsStore& operator=(const DailyListsStore&) = delete;

    // NotFound while there is no file yet. A country without lists gets the
    // world's.
    [[nodiscard]] QFuture<Result<DailyLists>> load() override;
    [[nodiscard]] QFuture<Result<DailyLists>> load(const QString& country) override;

private:
    // A file and what was last read from it. Worker thread only.
    struct ReadFile {
        QString path;
        QDateTime version;
        std::optional<DailyLists> lists;
    };

    // Worker thread only.
    [[nodiscard]] Result<DailyLists> listsFor(const QString& country);
    [[nodiscard]] static Result<DailyLists> read(ReadFile& file);

    const std::function<QString()> m_wantedCountry;
    // Both belong to the worker thread.
    ReadFile m_world;
    ReadFile m_country;
    // Last, so that its work is over before the lists go.
    QThreadPool m_worker;
};

} // namespace lmp::core::melometa
