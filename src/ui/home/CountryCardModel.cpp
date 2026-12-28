#include "ui/home/CountryCardModel.h"

#include "core/catalog/ContentLanguages.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/images/PlaceholderArtImageProvider.h"

#include <QUrl>

#include <algorithm>

namespace lmp::ui {

CountryCardModel::CountryCardModel(QObject* parent)
    : KeyedListModel(parent)
{
}

CountryCardModel::Card CountryCardModel::cardOf(const core::melometa::DailyLists::Country& country)
{
    Card card{.code = country.code,
              .name = core::catalog::regionDisplayName(country.code),
              .artists = {},
              .playlistId = country.playlistId};
    for (const core::catalog::CatalogItem& artist : country.artists) {
        card.artists.append(artist.title);
    }
    return card;
}

int CountryCardModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant CountryCardModel::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Card& card = m_cards.at(index.row());
    switch (role) {
    case NameRole:
        return card.name;
    case ArtistsRole:
        return card.artists.join(QStringLiteral(", "));
    case FacesRole: {
        // As the artists' own cards name them, so both show the same person.
        QStringList faces;
        for (const QString& artist : card.artists) {
            faces.append(QStringLiteral("artist:") + artist);
        }
        return faces;
    }
    case ArtworkUrlRole:
        return QUrl(PlaceholderArtImageProvider::countrySource(card.code));
    default:
        return {};
    }
}

QHash<int, QByteArray> CountryCardModel::roleNames() const
{
    return {{NameRole, "name"}, {ArtistsRole, "artists"}, {FacesRole, "faces"}, {ArtworkUrlRole, "artworkUrl"}};
}

QString CountryCardModel::codeAt(int row) const
{
    return row >= 0 && row < count() ? m_cards.at(row).code : QString();
}

bool CountryCardModel::hasArtists() const
{
    return std::ranges::any_of(m_cards, [](const Card& card) { return !card.artists.isEmpty(); });
}

std::optional<Route> CountryCardModel::routeAt(int row) const
{
    if (row < 0 || row >= count()) {
        return std::nullopt;
    }
    const Card& card = m_cards.at(row);
    return card.playlistId.isEmpty() ? catalog_routes::routeForCountry(card.code)
                                     : catalog_routes::routeForPlaylist(card.playlistId, card.name);
}

void CountryCardModel::setCards(const QList<Card>& cards)
{
    if (cards == m_cards) {
        return;
    }
    replaceRows(m_cards, cards, [](const Card& card) { return card.code; });
    emit countChanged();
}

} // namespace lmp::ui
