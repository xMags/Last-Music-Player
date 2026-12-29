#pragma once

#include "core/catalog/CatalogModels.h"

#include <QList>
#include <QString>

#include "core/async/Result.h"

// How catalogue data is grouped for the Browse page. Pure functions.
namespace lmp::core::catalog {

// What a list of the most played is called: "Top Songs" as a title, "Top
// songs" as a chart cover's label.
[[nodiscard]] QString topListTitle(ResourceType type);
[[nodiscard]] QString topListLabel(ResourceType type);

struct ChartSection {
    QString id;
    QString title;
    QList<ChartDescriptor> charts;
    bool partial = false;
};

// Whether a shelf holds one of the region's own charts, of its songs, albums
// or playlists. Those are cards of "Top charts", not rows.
[[nodiscard]] bool isRegionChart(const Shelf& shelf);

// "Top charts" (the region's own, then the genres') and "Top 25 by city"
// (the city charts, or the two city groups in order when discovery has
// them), each only when it has charts.
[[nodiscard]] QList<ChartSection> buildChartSections(const Discovery& discovery);

// How many charts or mood playlists a section shows before "See all".
[[nodiscard]] qsizetype chartPreviewCount(qsizetype total);
[[nodiscard]] qsizetype moodPreviewCount(qsizetype total);
// A chart section offers "See all" when it holds more than four charts.
[[nodiscard]] bool chartSectionShowsSeeAll(qsizetype total);

// The small label beside a catalogue shelf's title on artist and album
// pages (catalogShelfPill): by the shelf's id ("top-songs" is "Trending",
// "albums" "Discography", ...), else by what it lists; empty for neither.
[[nodiscard]] QString shelfPillLabel(const QString& shelfId, ResourceType type);

// A release row's date (catalog.ts releaseDateLabel): "12 Mar 2024" for a
// full date, the year alone otherwise.
[[nodiscard]] QString releaseDateLabel(const QString& releaseDate);

// Every item is an album without a song of its own: a page of them lists
// as release rows in the List view (isReleaseList).
[[nodiscard]] bool isReleaseList(const QList<CatalogItem>& items);

// An album page has one cover: every song shows it, since a song's own
// picture can be an unrelated thumbnail. Playlists and albums without a
// cover are left as they are.
void applyAlbumArtworkToTracks(Detail& detail);

// Why an album or playlist did not open: that the plan leaves it out, where
// that is so, else `otherwise`.
[[nodiscard]] QString pageFailureText(const Failure& failure, PageSource source, const QString& otherwise);

} // namespace lmp::core::catalog
