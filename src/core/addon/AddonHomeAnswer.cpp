#include "core/addon/AddonHomeAnswer.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <array>
#include <utility>

namespace lmp::core::addon {

namespace {

constexpr std::array kCategories{categories::NewSongs,       categories::NewReleases, categories::BiggestHits,
                                 categories::PopularArtists, categories::TopSongs,    categories::PopularAlbums,
                                 categories::GenreCharts,    categories::Countries};
// There are about 250.
constexpr qsizetype kMaxCountries = 300;

[[nodiscard]] QString categoryOf(const QJsonObject& row)
{
    const QString category = row.value(QLatin1StringView("category")).toString();
    return std::ranges::find(kCategories, category) != kCategories.end() ? category : QString();
}

[[nodiscard]] QString countryCode(const QJsonValue& value)
{
    static const QRegularExpression pattern(QStringLiteral("^[a-z]{2}$"));
    const QString code = value.toString().toLower();
    return pattern.match(code).hasMatch() ? code : QString();
}

[[nodiscard]] QStringList countriesOf(const QJsonValue& entries)
{
    QStringList countries;
    for (const QJsonValue& entry : entries.toArray()) {
        const QString code = countryCode(entry);
        if (!code.isEmpty() && !countries.contains(code) && countries.size() < kMaxCountries) {
            countries.append(code);
        }
    }
    return countries;
}

// Reads the one list the row holds.
void readList(AddonRow& row, const QJsonObject& object, const AddonHost& host)
{
    using catalog::ResourceType;

    row.songs = songsOf(object.value(QLatin1StringView("songs")), host, MaxPerRow);
    row.countries = countriesOf(object.value(QLatin1StringView("countries")));

    const std::array<std::pair<ResourceType, QList<catalog::CatalogItem>>, 3> cardLists{{
        {ResourceType::Album, albumsOf(object.value(QLatin1StringView("albums")), host, MaxPerRow)},
        {ResourceType::Artist, artistsOf(object.value(QLatin1StringView("artists")), host, MaxPerRow)},
        {ResourceType::Playlist, playlistsOf(object.value(QLatin1StringView("playlists")), host, MaxPerRow)},
    }};
    for (const auto& [type, cards] : cardLists) {
        if (!cards.isEmpty() && row.cards.isEmpty()) {
            row.cardType = type;
            row.cards = cards;
        }
    }
}

} // namespace

std::optional<QList<AddonRow>> parseHomeRows(const QByteArray& body, const AddonHost& host)
{
    const QJsonValue entries = QJsonDocument::fromJson(body).object().value(QLatin1StringView("rows"));
    if (!entries.isArray()) {
        return std::nullopt;
    }
    QList<AddonRow> rows;
    QSet<QString> seen;
    for (const QJsonValue& entry : entries.toArray()) {
        if (rows.size() == MaxRows) {
            break;
        }
        const QJsonObject object = entry.toObject();
        AddonRow row;
        row.id = idOf(object);
        row.title = textOf(object.value(QLatin1StringView("title")), MaxTitleLength);
        if (row.id.isEmpty() || row.title.isEmpty() || seen.contains(row.id)) {
            continue;
        }
        row.category = categoryOf(object);
        row.country = countryCode(object.value(QLatin1StringView("country")));
        readList(row, object, host);
        if (!row.songs.isEmpty() || !row.cards.isEmpty() || !row.countries.isEmpty()) {
            seen.insert(row.id);
            rows.append(row);
        }
    }
    return rows;
}

} // namespace lmp::core::addon
