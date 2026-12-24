import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A generated mix on Home (.playlist-card.home-mix-card, styles.css 792-870):
// a 184px square of the mix's diagonal gradient with a light sheen at the
// top, the badge in the top-left, its line at the bottom and a large faint
// sparkle in the top-right corner. It answers the pointer as every card does
// (CardFrame). A click plays the mix; an empty mix is faded and does nothing.
T.AbstractButton {
    id: card

    required property string mixId
    required property string title
    required property string badge
    required property string description
    required property color colorStart
    required property color colorEnd
    required property bool empty

    signal menuRequested(point at)

    implicitWidth: 184
    implicitHeight: 184
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: empty ? 0.72 : 1
    Accessible.name: qsTr("Play %1").arg(title)

    Keys.onMenuPressed: card.menuRequested(Qt.point(width / 2, height / 2))

    HoverHandler {
        id: pointer

        cursorShape: card.empty ? Qt.ArrowCursor : Qt.PointingHandCursor
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: eventPoint => card.menuRequested(eventPoint.position)
    }

    background: Item {
        CardFrame {
            anchors.fill: parent
            enabled: !card.empty
            hovered: card.hovered && !card.empty
            pointerAt: pointer.point.position
            // The sparkle runs past the top right corner.
            overflows: true

            DiagonalGradient {
                anchors.fill: parent
                radius: Theme.radiusXl
                startColor: card.colorStart
                endColor: card.colorEnd
            }

            Rectangle {
                anchors.fill: parent
                radius: Theme.radiusXl
                gradient: Gradient {
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.10) }
                    GradientStop { position: 0.4; color: "transparent" }
                }
            }

            Icon {
                anchors.right: parent.right
                anchors.rightMargin: -8
                y: -8
                name: "sparkle"
                size: 90
                color: "white"
                opacity: 0.18
            }
        }

        FocusRing {
            shown: card.visualFocus
        }
    }

    contentItem: Item {
        AppText {
            anchors.left: parent.left
            anchors.leftMargin: 14
            y: 14
            width: parent.width - 28 - 30
            text: card.badge
            font: Theme.mixBadge
            color: "white"
            opacity: 0.95
            elide: Text.ElideRight
        }

        AppText {
            anchors.left: parent.left
            anchors.leftMargin: 14
            width: parent.width - 28
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 14
            text: card.description
            font: Theme.mixBlurb
            lineHeight: Theme.lineHeightMixBlurb
            lineHeightMode: Text.FixedHeight
            color: "white"
            opacity: 0.94
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
    }
}
