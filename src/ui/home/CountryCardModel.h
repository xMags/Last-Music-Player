#pragma once

#include "core/melometa/DailyLists.h"
#include "ui/models/KeyedListModel.h"
#include "ui/navigation/Route.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <optional>

namespace lmp::ui {

// Countries as cards: a picture, the name, and the artists who lead there.
//
// GUI thread only.
class CountryCardModel : public KeyedListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by the pages")

    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    // Whether any country has artists to show.
    Q_PROPERTY(bool hasArtists READ hasArtists NOTIFY countChanged FINAL)

public:
    struct Card {
        QString code;
        QString name;
        QStringList artists;
        // As DailyLists::Country::playlistId.
        QString playlistId = {};

        friend bool operator==(const Card&, const Card&) = default;
    };

    enum Role {
        NameRole = Qt::UserRole + 1,
        // The artists' names in one line.
        ArtistsRole,
        // Picks each artist's drawing (ArtTile::artworkId).
        FacesRole,
        ArtworkUrlRole,
    };
    Q_ENUM(Role)

    explicit CountryCardModel(QObject* parent = nullptr);

    [[nodiscard]] static Card cardOf(const core::melometa::DailyLists::Country& country);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const { return static_cast<int>(m_cards.size()); }
    [[nodiscard]] bool hasArtists() const;
    // Empty for a row that is not there.
    [[nodiscard]] QString codeAt(int row) const;
    // The page of the country in a row; nothing when there is no such row.
    [[nodiscard]] std::optional<Route> routeAt(int row) const;

    void setCards(const QList<Card>& cards);

signals:
    void countChanged();

private:
    QList<Card> m_cards;
};

} // namespace lmp::ui
