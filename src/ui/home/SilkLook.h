#pragma once

#include <QColor>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace lmp::ui {

// How the silk of a mix's card looks (SilkPicture.qml): its colours, from the deepest
// shade to the brightest, and the number that lays its folds in their own way.
class SilkLook {
    Q_GADGET
    QML_VALUE_TYPE(silkLook)

    Q_PROPERTY(QColor deep MEMBER deep FINAL)
    Q_PROPERTY(QColor body MEMBER body FINAL)
    Q_PROPERTY(QColor warm MEMBER warm FINAL)
    Q_PROPERTY(QColor light MEMBER light FINAL)
    Q_PROPERTY(double seed MEMBER seed FINAL)

public:
    QColor deep;
    QColor body;
    QColor warm;
    QColor light;
    double seed = 0;

    // The look of the mix with this cover (HomeMix::cover); the first one for an unknown cover.
    [[nodiscard]] static SilkLook forCover(const QString& cover);

    friend bool operator==(const SilkLook&, const SilkLook&) = default;
};

} // namespace lmp::ui
