#include "ui/home/HomeListModels.h"

#include <algorithm>
#include <utility>

namespace lmp::ui {

HomeSectionListModel::HomeSectionListModel(QObject* parent)
    : KeyedListModel(parent)
{
}

int HomeSectionListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant HomeSectionListModel::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const Section& section = m_sections.at(index.row());
    switch (role) {
    case KeyRole:
        return section.key;
    case TitleRole:
        return section.title;
    case TierRole:
        return section.tier;
    case CapabilityRole:
        return section.capability;
    case KindRole:
        return section.kind;
    case LinkRole:
        return section.link;
    case PendingRole:
        return section.pending;
    default:
        return {};
    }
}

QHash<int, QByteArray> HomeSectionListModel::roleNames() const
{
    return {{KeyRole, "key"},
            {TitleRole, "title"},
            {TierRole, "tier"},
            {CapabilityRole, "capability"},
            {KindRole, "kind"},
            {LinkRole, "link"},
            {PendingRole, "pending"}};
}

void HomeSectionListModel::setSections(QList<Section> sections)
{
    if (sections == m_sections) {
        return;
    }
    const int before = count();
    replaceRows(m_sections, sections, [](const Section& section) { return section.key; });
    if (count() != before) {
        emit countChanged();
    }
}

QString HomeSectionListModel::titleOf(const QString& key) const
{
    const auto found = std::find_if(m_sections.cbegin(), m_sections.cend(),
                                    [&key](const Section& section) { return section.key == key; });
    return found == m_sections.cend() ? QString() : found->title;
}

HomeMixListModel::HomeMixListModel(QObject* parent)
    : KeyedListModel(parent)
{
}

int HomeMixListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant HomeMixListModel::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const Card& card = m_cards.at(index.row());
    switch (role) {
    case MixIdRole:
        return card.id;
    case TitleRole:
        return card.title;
    case BadgeRole:
        return card.badge;
    case DescriptionRole:
        return card.description;
    case ColorStartRole:
        return card.colorStart;
    case ColorEndRole:
        return card.colorEnd;
    case EmptyRole:
        return card.empty;
    default:
        return {};
    }
}

QHash<int, QByteArray> HomeMixListModel::roleNames() const
{
    return {{MixIdRole, "mixId"},           {TitleRole, "title"},       {BadgeRole, "badge"},
            {DescriptionRole, "description"}, {ColorStartRole, "colorStart"}, {ColorEndRole, "colorEnd"},
            {EmptyRole, "empty"}};
}

void HomeMixListModel::setCards(QList<Card> cards)
{
    if (cards == m_cards) {
        return;
    }
    const int before = count();
    replaceRows(m_cards, cards, [](const Card& card) { return card.id; });
    if (count() != before) {
        emit countChanged();
    }
}

QString HomeMixListModel::idAt(int row) const
{
    return row >= 0 && row < count() ? m_cards.at(row).id : QString();
}

} // namespace lmp::ui
