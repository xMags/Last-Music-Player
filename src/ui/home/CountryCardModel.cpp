#include "ui/home/CountryCardModel.h"

#include "core/catalog/ContentLanguages.h"

#include <utility>

namespace lmp::ui {

CountryCardModel::CountryCardModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

CountryCardModel::Card CountryCardModel::cardOf(const core::melometa::DailyLists::Country& country)
{
    Card card{.code = country.code, .name = core::catalog::regionDisplayName(country.code), .artists = {}};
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
    default:
        return {};
    }
}

QHash<int, QByteArray> CountryCardModel::roleNames() const
{
    return {{NameRole, "name"}, {ArtistsRole, "artists"}, {FacesRole, "faces"}};
}

QString CountryCardModel::codeAt(int row) const
{
    return row >= 0 && row < count() ? m_cards.at(row).code : QString();
}

void CountryCardModel::setCards(QList<Card> cards)
{
    if (cards == m_cards) {
        return;
    }
    beginResetModel();
    m_cards = std::move(cards);
    endResetModel();
    emit countChanged();
}

} // namespace lmp::ui
