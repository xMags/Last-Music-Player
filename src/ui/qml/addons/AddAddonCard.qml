import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// The place where the next playback addon goes: a low dashed row that adds one.
T.AbstractButton {
    id: card

    // There is no playback addon yet.
    property bool first: false

    text: first ? qsTr("Add a playback addon") : qsTr("Add another")
    readonly property string description: first
        ? qsTr("Run your own and add its address here. It plays the songs you find.")
        : qsTr("Asked when the others don't have a song.")

    implicitHeight: Math.max(92, words.implicitHeight + 2 * 18)
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: text
    Accessible.description: description

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    background: Item {
        DashedFrame {
            anchors.fill: parent
            radius: AddonsStyle.cardRadius
            color: AddonsStyle.dash
            fill: card.hovered || card.down ? Theme.hover : "transparent"
        }

        FocusRing {
            shown: card.visualFocus
            controlRadius: AddonsStyle.cardRadius
        }
    }

    contentItem: Item {
        RowLayout {
            id: words

            anchors.centerIn: parent
            width: Math.min(implicitWidth, card.width - 2 * 18)
            spacing: 16

            Rectangle {
                Layout.alignment: Qt.AlignCenter
                implicitWidth: 44
                implicitHeight: 44
                radius: 22
                color: Theme.accentSoft

                Icon {
                    anchors.centerIn: parent
                    name: "plus"
                    size: 22
                    color: Theme.accentColor
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0

                AppText {
                    Layout.fillWidth: true
                    text: card.text
                    font: Theme.searchTopTitle
                    color: Theme.fg
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                }

                AppText {
                    Layout.fillWidth: true
                    text: card.description
                    font: Theme.viewSubtitle
                    color: Theme.fgSecondary
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                }
            }
        }
    }
}
