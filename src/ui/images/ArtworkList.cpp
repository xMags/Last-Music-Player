#include "ui/images/ArtworkList.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>

#include <algorithm>
#include <array>
#include <span>
#include <utility>

#include "core/catalog/MusicGenres.h"
#include "core/model/ArtworkPlaceholder.h"
#include "ui/theme/ThemePalette.h"

namespace lmp::ui {

namespace {

constexpr int kGradientCount = static_cast<int>(kArtworkGradientCount);
constexpr QLatin1StringView kArtistPrefix{"artist:"};
// Only this app has these, so the shared list does not name them.
constexpr std::array kOwnMixCovers{QLatin1StringView("discovery-mix"), QLatin1StringView("braid"), QLatin1StringView("knot"),
                                   QLatin1StringView("rings"), QLatin1StringView("twist")};
constexpr std::array kOwnSpots{QLatin1StringView("addon-plug"), QLatin1StringView("cover-wall")};

[[nodiscard]] QJsonObject readList()
{
    QFile file(QStringLiteral(":/placeholderart/artwork.json"));
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

[[nodiscard]] QStringList namesIn(const QJsonValue& value)
{
    QStringList names;
    for (const QJsonValue& name : value.toArray()) {
        names.append(name.toString());
    }
    return names;
}

[[nodiscard]] QStringList ownNames(std::span<const QLatin1StringView> own)
{
    return QStringList(own.begin(), own.end());
}

[[nodiscard]] ArtworkList::GenreArt genreArtIn(const QJsonObject& genre)
{
    return {.cover = genre.value(QLatin1StringView("cover")).toString(),
            .object = genre.value(QLatin1StringView("tile")).toString()};
}

} // namespace

const ArtworkList& ArtworkList::shared()
{
    static const ArtworkList list;
    return list;
}

ArtworkList::ArtworkList()
{
    const QJsonObject list = readList();
    for (const QJsonValue& coversOfGradient : list.value(QLatin1StringView("covers")).toArray()) {
        m_covers.append(namesIn(coversOfGradient));
    }
    m_artists = namesIn(list.value(QLatin1StringView("artists")));

    for (const QJsonValue& value : list.value(QLatin1StringView("genres")).toArray()) {
        const QJsonObject genre = value.toObject();
        m_genres.append({.words = namesIn(genre.value(QLatin1StringView("words"))), .art = genreArtIn(genre)});
    }
    m_unknownGenre = genreArtIn(list.value(QLatin1StringView("unknownGenre")).toObject());
    for (const Genre& genre : std::as_const(m_genres)) {
        if (!genre.art.cover.isEmpty()) {
            m_genreCovers.append(genre.art.cover);
        }
    }
    m_genreCovers.append(m_unknownGenre.cover);

    readCities(list.value(QLatin1StringView("cities")).toObject());

    m_playlistCovers = namesIn(list.value(QLatin1StringView("mixes"))) + ownNames(kOwnMixCovers);
    m_spots = namesIn(list.value(QLatin1StringView("spots"))) + ownNames(kOwnSpots);
    m_accentLayers = namesIn(list.value(QLatin1StringView("accentLayers")));

    const QJsonObject objects = list.value(QLatin1StringView("tiles")).toObject();
    for (auto object = objects.constBegin(); object != objects.constEnd(); ++object) {
        const QJsonArray colours = object.value().toArray();
        m_objects.insert(object.key(), {.edge = QColor(colours.at(0).toString()), .middle = QColor(colours.at(1).toString())});
    }
}

// Lower case without accents, "&" as "and" and every other sign as a space.
QString ArtworkList::normalised(QStringView name)
{
    return core::catalog::normalizeGenreName(name);
}

void ArtworkList::readCities(const QJsonObject& cities)
{
    for (auto city = cities.constBegin(); city != cities.constEnd(); ++city) {
        m_cityNames.append(city.key());
        m_cities.insert(normalised(city.key()), city.key());
        for (const QString& otherName : namesIn(city.value())) {
            m_cities.insert(normalised(otherName), city.key());
        }
    }
}

QString ArtworkList::coverFor(const QString& id) const
{
    // In the hue of the item's gradient, which also tints what is around the cover.
    const int coversPerGradient = static_cast<int>(m_covers.size()) / kGradientCount;
    const int gradient = core::ArtworkPlaceholder::gradientIndexForId(id, kGradientCount);
    const int cover = core::ArtworkPlaceholder::drawingIndexForId(id, kGradientCount, coversPerGradient);
    return m_covers.value(gradient * coversPerGradient + cover);
}

QString ArtworkList::artistFor(const QString& nameOrArtworkId) const
{
    const QStringView name = nameOrArtworkId.startsWith(kArtistPrefix)
        ? QStringView(nameOrArtworkId).sliced(kArtistPrefix.size())
        : QStringView(nameOrArtworkId);
    const int count = static_cast<int>(m_artists.size());
    return m_artists.value(
        core::ArtworkPlaceholder::drawingIndexForId(normalised(name), kGradientCount, count));
}

const ArtworkList::GenreArt& ArtworkList::genreFor(const QString& name) const
{
    // Whole words only: "trap" is not in "trapeze".
    const QString words = QLatin1Char(' ') + normalised(name) + QLatin1Char(' ');
    const auto isNamed = [&words](const QString& word) {
        return words.contains(QLatin1Char(' ') + word + QLatin1Char(' '));
    };
    const auto known = std::ranges::find_if(
        m_genres, [&isNamed](const Genre& genre) { return std::ranges::any_of(genre.words, isNamed); });
    return known != m_genres.cend() ? known->art : m_unknownGenre;
}

} // namespace lmp::ui
