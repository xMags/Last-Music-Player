#pragma once

#include "core/melometa/DailyLists.h"
#include "ui/models/KeyedListModel.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

namespace lmp::ui {

// Countries as cards: the name, and the artists who lead there.
//
// GUI thread only.
class CountryCardModel : public KeyedListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by the pages")

    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    struct Card {
        // What Route::Kind::Country opens.
        QString code;
        QString name;
        QStringList artists;

        friend bool operator==(const Card&, const Card&) = default;
    };

    enum Role {
        NameRole = Qt::UserRole + 1,
        // The artists' names in one line.
        ArtistsRole,
        // Picks each artist's drawing (ArtTile::artworkId).
        FacesRole,
    };
    Q_ENUM(Role)

    explicit CountryCardModel(QObject* parent = nullptr);

    [[nodiscard]] static Card cardOf(const core::melometa::DailyLists::Country& country);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const { return static_cast<int>(m_cards.size()); }
    // Empty for a row that is not there.
    [[nodiscard]] QString codeAt(int row) const;

    void setCards(const QList<Card>& cards);

signals:
    void countChanged();

private:
    QList<Card> m_cards;
};

} // namespace lmp::ui
