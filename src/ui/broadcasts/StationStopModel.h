#pragma once

#include "ui/broadcasts/StationStops.h"
#include "ui/images/RadioArt.h"
#include "ui/models/KeyedListModel.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace lmp::ui {

// The stops of the Live radio page's dial, as it shows them: a name, a radio and the
// colours behind it. GUI thread only.
class StationStopModel : public KeyedListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.stations")

    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Role {
        NameRole = Qt::UserRole + 1,
        PictureRole,
        EdgeRole,
        MiddleRole,
    };
    Q_ENUM(Role)

    explicit StationStopModel(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const { return static_cast<int>(m_rows.size()); }
    void setStops(const QList<StationStop>& stops);

signals:
    void countChanged();

private:
    struct Row {
        QString key;
        QString name;
        QString radio;
        RadioColours colours;

        friend bool operator==(const Row&, const Row&) = default;
    };

    [[nodiscard]] static Row savedRow();
    [[nodiscard]] static Row rowOf(core::stations::Sound sound, const RadioLook& look);

    QList<Row> m_rows;
};

} // namespace lmp::ui
