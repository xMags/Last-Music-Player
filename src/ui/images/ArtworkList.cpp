#include "ui/images/ArtworkList.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>

#include "core/catalog/MusicGenres.h"
#include "core/model/ArtworkPlaceholder.h"
#include "ui/theme/ThemePalette.h"

namespace lmp::ui {

namespace {

constexpr int kGradientCount = static_cast<int>(kArtworkGradientCount);
constexpr QLatin1StringView kArtistPrefix{"artist:"};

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
        core::ArtworkPlaceholder::drawingIndexForId(core::catalog::normalizeGenreName(name), kGradientCount, count));
}

} // namespace lmp::ui
