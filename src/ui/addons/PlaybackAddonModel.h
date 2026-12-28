#pragma once

#include "core/addon/AddonList.h"
#include "ui/models/KeyedListModel.h"

#include <QColor>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

namespace lmp::ui {

// The playback addons as cards, in the order they are asked.
class PlaybackAddonModel : public KeyedListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.addons")

public:
    enum Role {
        AddonIdRole = Qt::UserRole + 1,
        NameRole,
        AddressRole,
        SentenceRole,
        AbilitiesRole,
        LogoRole,
        ColourRole,
        PicturesRole,
        StatusRole,
        NeedsKeyRole,
    };

    enum class Status {
        // Switched off, or paused with the others.
        Off,
        // Nothing to say yet.
        Unknown,
        Checking,
        Ready,
        Unreachable,
        WrongKey,
    };
    Q_ENUM(Status)

    struct Card {
        core::addon::PlaybackAddon addon;
        Status status = Status::Unknown;
        // What it is there for.
        QString sentence;
        QColor colour;
        // The objects on the card: a small one, the large one and another small one.
        QStringList pictures;

        friend bool operator==(const Card&, const Card&) = default;
    };

    using KeyedListModel::KeyedListModel;

    void show(const QList<Card>& cards);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    // An addon's address as it is shown: without "http://" or "https://".
    [[nodiscard]] static QString shownAddress(const QString& baseUrl);
    // What an image shows for an addon's logo; empty when it has none.
    [[nodiscard]] static QUrl shownLogo(const QString& logoUrl);

private:
    QList<Card> m_cards;
};

} // namespace lmp::ui
