#include "core/catalog/CatalogPresentation.h"

#include <QCoreApplication>
#include <QHash>
#include <QRegularExpression>
#include <QLocale>
#include <QDate>

#include <algorithm>
#include <iterator>

namespace lmp::core::catalog {

namespace {

struct CatalogTexts {
    Q_DECLARE_TR_FUNCTIONS(Catalog)
};

[[nodiscard]] QList<ChartDescriptor> chartsOfKind(const Discovery& discovery, ChartKind kind)
{
    QList<ChartDescriptor> charts;
    std::ranges::copy_if(discovery.charts, std::back_inserter(charts),
                         [kind](const ChartDescriptor& chart) { return chart.ref.kind == kind; });
    return charts;
}

// The service lists few of them as charts to open; the others are made from
// their shelves.
[[nodiscard]] QList<ChartDescriptor> regionCharts(const Discovery& discovery)
{
    QList<ChartDescriptor> charts = chartsOfKind(discovery, ChartKind::Global);
    for (const Shelf& shelf : discovery.shelves) {
        const auto isListed = [&shelf](const ChartDescriptor& chart) { return chart.ref == *shelf.chart; };
        if (!isRegionChart(shelf) || shelf.items.isEmpty() || std::ranges::any_of(charts, isListed)) {
            continue;
        }
        charts.append({.ref = *shelf.chart,
                       .name = discovery.regionName,
                       .title = shelf.title,
                       .subtitle = {},
                       .regionName = discovery.regionName});
    }
    return charts;
}

} // namespace

QString topListTitle(ResourceType type)
{
    switch (type) {
    case ResourceType::Song:
        return CatalogTexts::tr("Top Songs");
    case ResourceType::Album:
        return CatalogTexts::tr("Top Albums");
    case ResourceType::Playlist:
        return CatalogTexts::tr("Top Playlists");
    case ResourceType::Artist:
        return CatalogTexts::tr("Top Artists");
    case ResourceType::Unknown:
        break;
    }
    return QStringLiteral("Top ");
}

QString topListLabel(ResourceType type)
{
    switch (type) {
    case ResourceType::Song:
        return CatalogTexts::tr("Top songs");
    case ResourceType::Album:
        return CatalogTexts::tr("Top albums");
    case ResourceType::Playlist:
        return CatalogTexts::tr("Top playlists");
    case ResourceType::Artist:
        return CatalogTexts::tr("Top artists");
    case ResourceType::Unknown:
        break;
    }
    return QStringLiteral("Top ");
}

bool isRegionChart(const Shelf& shelf)
{
    return shelf.chart && shelf.chart->kind == ChartKind::Global;
}

QList<ChartSection> buildChartSections(const Discovery& discovery)
{
    ChartSection explore{QStringLiteral("explore"), CatalogTexts::tr("Top charts"), {}, false};
    explore.charts = regionCharts(discovery) + chartsOfKind(discovery, ChartKind::Genre);
    ChartSection cities{QStringLiteral("cities"), CatalogTexts::tr("Top 25 by city"), {}, false};
    cities.charts = chartsOfKind(discovery, ChartKind::City);
    if (discovery.cityChartGroups) {
        const CityChartGroups& groups = *discovery.cityChartGroups;
        cities.charts = groups.indian.charts + groups.international.charts;
        cities.partial = groups.indian.partial || groups.international.partial;
    }
    QList<ChartSection> sections;
    if (!explore.charts.isEmpty()) {
        sections.append(std::move(explore));
    }
    if (!cities.charts.isEmpty()) {
        sections.append(std::move(cities));
    }
    return sections;
}

qsizetype chartPreviewCount(qsizetype total)
{
    return std::clamp<qsizetype>(total, 0, 18);
}

qsizetype moodPreviewCount(qsizetype total)
{
    return std::clamp<qsizetype>(total, 0, 12);
}

bool chartSectionShowsSeeAll(qsizetype total)
{
    return total > 4;
}

void applyAlbumArtworkToTracks(Detail& detail)
{
    if (detail.item.type != ResourceType::Album || detail.item.artworkUrl.isEmpty()) {
        return;
    }
    for (Track& track : detail.tracks) {
        track.artworkUrl = detail.item.artworkUrl;
    }
}

QString shelfPillLabel(const QString& shelfId, ResourceType type)
{
    const QHash<QString, QString> labels{
        {QStringLiteral("top-songs"), CatalogTexts::tr("Trending")},
        {QStringLiteral("top-albums"), CatalogTexts::tr("Popular")},
        {QStringLiteral("top-playlists"), CatalogTexts::tr("Curated")},
        {QStringLiteral("moods-activities"), CatalogTexts::tr("For the moment")},
        {QStringLiteral("top-music-videos"), CatalogTexts::tr("Watch")},
        {QStringLiteral("top-videos"), CatalogTexts::tr("Watch")},
        {QStringLiteral("latest-release"), CatalogTexts::tr("New")},
        {QStringLiteral("new-releases"), CatalogTexts::tr("Albums")},
        {QStringLiteral("new-release-songs"), CatalogTexts::tr("Songs")},
        {QStringLiteral("biggest-hits"), CatalogTexts::tr("Hits")},
        {QStringLiteral("albums"), CatalogTexts::tr("Discography")},
        {QStringLiteral("singles"), CatalogTexts::tr("Releases")},
        {QStringLiteral("similar-artists"), CatalogTexts::tr("Discover")},
        {QStringLiteral("popular-artists"), CatalogTexts::tr("Artists")},
    };
    if (const auto found = labels.constFind(shelfId.toLower()); found != labels.constEnd()) {
        return found.value();
    }
    switch (type) {
    case ResourceType::Song:
        return CatalogTexts::tr("Music");
    case ResourceType::Album:
        return CatalogTexts::tr("Albums");
    case ResourceType::Playlist:
        return CatalogTexts::tr("Collections");
    case ResourceType::Artist:
        return CatalogTexts::tr("Artists");
    case ResourceType::Unknown:
        break;
    }
    return {};
}

QString releaseDateLabel(const QString& releaseDate)
{
    static const QRegularExpression fullDate(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}"));
    if (!fullDate.match(releaseDate).hasMatch()) {
        return releaseDate.left(4);
    }
    const QDate date = QDate::fromString(releaseDate.left(10), Qt::ISODate);
    if (!date.isValid()) {
        return releaseDate.left(4);
    }
    // British English writes the day first, as this form does.
    const QLocale language;
    const QLocale names = language.language() == QLocale::English ? QLocale(QLocale::English, QLocale::UnitedKingdom) : language;
    return names.toString(date, QStringLiteral("d MMM yyyy"));
}

QString pageFailureText(const Failure& failure, PageSource source, const QString& otherwise)
{
    const bool isLeftOut = source == PageSource::Plan && failure.kind == FailureKind::Forbidden;
    return isLeftOut ? CatalogTexts::tr("Your plan doesn't include this music.") : otherwise;
}

bool isReleaseList(const QList<CatalogItem>& items)
{
    return !items.isEmpty() && std::all_of(items.cbegin(), items.cend(), [](const CatalogItem& item) {
        return item.type == ResourceType::Album && !item.track;
    });
}

} // namespace lmp::core::catalog
