#include "core/catalog/GenreChart.h"

#include "core/catalog/MusicGenres.h"

#include <QRegularExpression>
#include <QStringList>

namespace lmp::core::catalog {

namespace {

// The genres in a name that joins several. "R&B" has no spaces round its sign and stays whole.
[[nodiscard]] QStringList genresIn(const QString& name)
{
    static const QRegularExpression between(QStringLiteral(R"(\s+&\s+|/|,)"));

    QStringList genres;
    for (const QString& part : name.split(between)) {
        QString genre = normalizeGenreName(part);
        // "Soundtracks" and "Soundtrack" are one.
        if (genre.endsWith(QLatin1Char('s'))) {
            genre.chop(1);
        }
        if (!genre.isEmpty()) {
            genres.append(genre);
        }
    }
    return genres;
}

[[nodiscard]] bool listsSongsOfGenre(const ChartDescriptor& chart)
{
    return chart.ref.kind == ChartKind::Genre && chart.ref.resourceType == ResourceType::Song;
}

} // namespace

std::optional<ChartDescriptor> genreChartFor(const QList<ChartDescriptor>& charts, const QString& genre)
{
    for (const QString& wanted : genresIn(genre)) {
        std::optional<ChartDescriptor> best;
        qsizetype fewestGenres = 0;
        for (const ChartDescriptor& chart : charts) {
            const QStringList genres = genresIn(chart.name);
            if (!listsSongsOfGenre(chart) || !genres.contains(wanted) || (best && genres.size() >= fewestGenres)) {
                continue;
            }
            best = chart;
            fewestGenres = genres.size();
        }
        if (best) {
            return best;
        }
    }
    return std::nullopt;
}

} // namespace lmp::core::catalog
