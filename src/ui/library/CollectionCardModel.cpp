#include "ui/library/CollectionCardModel.h"

#include "ui/images/PlaceholderArtImageProvider.h"

namespace lmp::ui {

CollectionCardModel::CollectionCardModel(QObject* parent)
    : KeyedListModel(parent)
{
}

int CollectionCardModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant CollectionCardModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= count()) {
        return {};
    }
    const Card& card = m_cards.at(index.row());
    switch (role) {
    case KindRole:
        return card.kind;
    case KeyRole:
        return card.key;
    case TitleRole:
        return card.title;
    case SubtitleRole:
        return card.subtitle;
    case ArtworkUrlRole:
        return card.artworkUrl;
    case ArtworkIdRole:
        return card.artworkId.isEmpty() ? card.kind + QLatin1Char(':') + card.key : card.artworkId;
    case RoundRole:
        return card.round || card.kind == QLatin1StringView("artist");
    case TileObjectRole:
        return card.tileObject;
    case TileColorRole:
        return PlaceholderArtImageProvider::tileColour(card.tileObject);
    case FollowedRole:
        return card.followed;
    case LabelRole:
        return card.label;
    case SilkRole:
        return QVariant::fromValue(card.silk);
    default:
        return {};
    }
}

QHash<int, QByteArray> CollectionCardModel::roleNames() const
{
    return {
        {KindRole, "kind"},
        {KeyRole, "key"},
        {TitleRole, "title"},
        {SubtitleRole, "subtitle"},
        {ArtworkUrlRole, "artworkUrl"},
        {ArtworkIdRole, "artworkId"},
        {RoundRole, "round"},
        {TileObjectRole, "tileObject"},
        {TileColorRole, "tileColor"},
        {FollowedRole, "followed"},
        {LabelRole, "label"},
        {SilkRole, "silk"},
    };
}

CollectionCardModel::Card CollectionCardModel::cardAt(int row) const
{
    return row >= 0 && row < count() ? m_cards.at(row) : Card{};
}

int CollectionCardModel::rowOf(const QString& key) const
{
    for (int row = 0; row < count(); ++row) {
        if (m_cards.at(row).key == key) {
            return row;
        }
    }
    return -1;
}

void CollectionCardModel::setCards(const QList<Card>& cards)
{
    if (cards == m_cards) {
        return;
    }
    replaceRows(m_cards, cards, [](const Card& card) { return card.kind + QLatin1Char('|') + card.key; });
    emit countChanged();
}

} // namespace lmp::ui
