#include "ui/addons/PlaybackAddonModel.h"

#include "ui/addons/AddonAbilityTexts.h"
#include "ui/player/CoverSource.h"

namespace lmp::ui {

void PlaybackAddonModel::show(const QList<Card>& cards)
{
    replaceRows(m_cards, cards, [](const Card& card) { return card.addon.id; });
}

int PlaybackAddonModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_cards.size());
}

QVariant PlaybackAddonModel::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Card& card = m_cards.at(index.row());
    switch (role) {
    case AddonIdRole:
        return card.addon.id;
    case NameRole:
        return card.addon.name;
    case AddressRole:
        return shownAddress(card.addon.baseUrl);
    case SentenceRole:
        return card.sentence;
    case AbilitiesRole:
        return addonAbilityLabels(card.addon.abilities);
    case LogoRole:
        return shownLogo(card.addon.logoUrl);
    case ColourRole:
        return card.colour;
    case PicturesRole:
        return card.pictures;
    case StatusRole:
        return QVariant::fromValue(card.status);
    case NeedsKeyRole:
        return card.addon.needsKey;
    default:
        return {};
    }
}

QHash<int, QByteArray> PlaybackAddonModel::roleNames() const
{
    return {{AddonIdRole, "addonId"},
            {NameRole, "name"},
            {AddressRole, "address"},
            {SentenceRole, "sentence"},
            {AbilitiesRole, "abilities"},
            {LogoRole, "logoSource"},
            {ColourRole, "colour"},
            {PicturesRole, "pictures"},
            {StatusRole, "status"},
            {NeedsKeyRole, "needsKey"}};
}

QString PlaybackAddonModel::shownAddress(const QString& baseUrl)
{
    return baseUrl.section(QStringLiteral("://"), 1);
}

QUrl PlaybackAddonModel::shownLogo(const QString& logoUrl)
{
    if (logoUrl.isEmpty()) {
        return {};
    }
    return CoverSource{.kind = CoverSource::Kind::Remote, .path = {}, .url = QUrl(logoUrl)}.displayUrl();
}

} // namespace lmp::ui
