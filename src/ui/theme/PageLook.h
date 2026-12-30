#pragma once

#include <QColor>
#include <QObject>
#include <QtQml/qqmlregistration.h>

namespace lmp::ui {

// The colours of a page that is tinted by its picture (PictureGround.qml). The tint is a
// hint: a dark page stays near black and a light one near white.
class PageLook {
    Q_GADGET
    QML_VALUE_TYPE(pageLook)

    Q_PROPERTY(QColor ground MEMBER ground FINAL)
    // A shade of the ground for the picture's top, under the window's buttons.
    Q_PROPERTY(QColor deep MEMBER deep FINAL)
    Q_PROPERTY(QColor text MEMBER text FINAL)
    Q_PROPERTY(QColor quiet MEMBER quiet FINAL)
    Q_PROPERTY(QColor line MEMBER line FINAL)
    // What a button beside Play stands on, and those at the row's far end.
    Q_PROPERTY(QColor button MEMBER button FINAL)
    Q_PROPERTY(QColor farButton MEMBER farButton FINAL)
    Q_PROPERTY(QColor buttonHover MEMBER buttonHover FINAL)
    Q_PROPERTY(QColor rowHover MEMBER rowHover FINAL)
    // Back, which lies on the picture itself.
    Q_PROPERTY(QColor glass MEMBER glass FINAL)
    Q_PROPERTY(QColor glassEdge MEMBER glassEdge FINAL)
    // White is easier to read than black on the picture's sides.
    Q_PROPERTY(bool hasDarkPicture MEMBER hasDarkPicture FINAL)

public:
    QColor ground;
    QColor deep;
    QColor text;
    QColor quiet;
    QColor line;
    QColor button;
    QColor farButton;
    QColor buttonHover;
    QColor rowHover;
    QColor glass;
    QColor glassEdge;
    bool hasDarkPicture = false;

    // The look of a page whose picture has the colour `cover`; without one, or with a
    // transparent one, it keeps to `plainGround`.
    [[nodiscard]] static PageLook of(const QColor& cover, const QColor& plainGround, bool isDark);

    friend bool operator==(const PageLook&, const PageLook&) = default;
};

} // namespace lmp::ui
