#pragma once

#include <QList>
#include <QString>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include "ui/home/SilkLook.h"
#include "ui/models/KeyedListModel.h"

namespace lmp::ui {

// The cards of a grid: playlists, albums, artists, genres. Each card knows
// how to draw its cover (a picture, or the stand-in for its id) and what it opens.
//
// GUI thread only.
class CollectionCardModel : public KeyedListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by a page's view model")

    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    struct Card {
        // "playlist", "system", "mix", "album", "artist" or "genre".
        QString kind;
        // What the card opens: a playlist or album key, a system playlist
        // id, an artist or genre name.
        QString key;
        QString title;
        QString subtitle;
        QUrl artworkUrl;
        QString artworkId;
        // What is on a browse tile: an object (ArtworkList::objects), or a radio ("radio/jazz").
        QString tileObject;
        // A round cover for another kind of card (a catalogue artist).
        bool round = false;
        // A mix's: the label over its name and the silk of its card.
        QString label;
        SilkLook silk;
        // An account artist the listener follows (the heart on its cover).
        bool followed = false;

        friend bool operator==(const Card&, const Card&) = default;
    };

    enum Role {
        KindRole = Qt::UserRole + 1,
        KeyRole,
        TitleRole,
        SubtitleRole,
        ArtworkUrlRole,
        ArtworkIdRole,
        RoundRole,
        TileObjectRole,
        TileColorRole,
        FollowedRole,
        LabelRole,
        SilkRole,
    };
    Q_ENUM(Role)

    explicit CollectionCardModel(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const { return static_cast<int>(m_cards.size()); }
    [[nodiscard]] Card cardAt(int row) const;
    // Empty past the end; -1 for a key no card has.
    Q_INVOKABLE QString keyAt(int row) const { return cardAt(row).key; }
    Q_INVOKABLE int rowOf(const QString& key) const;

    // Cards that open the same thing as before keep their items in the views.
    void setCards(const QList<Card>& cards);

signals:
    void countChanged();

private:
    QList<Card> m_cards;
};

} // namespace lmp::ui
