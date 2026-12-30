import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// The top of Settings: its name, and on a topic's page the way back to it before the topic's
// own name. Its children stand at the end of the line.
Column {
    id: header

    // Empty on the first page.
    property string topic: ""
    default property alias trailing: slot.data

    topPadding: 14
    bottomPadding: 20

    component Title: AppText {
        font: Theme.homeHeading
        lineHeight: Theme.lineHeightHomeHeading
        lineHeightMode: Text.FixedHeight
        color: Theme.fg
        elide: Text.ElideRight
        Accessible.role: Accessible.Heading
    }

    RowLayout {
        width: header.width
        spacing: 12

        T.AbstractButton {
            id: up

            visible: header.topic !== ""
            implicitWidth: upText.implicitWidth
            implicitHeight: upText.implicitHeight
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            Accessible.role: Accessible.Link
            Accessible.name: heading.root
            onClicked: App.navigator.openSettings()

            HoverHandler { cursorShape: Qt.PointingHandCursor }

            contentItem: Title {
                id: upText

                text: heading.root
                color: up.hovered ? Theme.fg : Theme.fgSecondary
                Accessible.ignored: true
            }

            background: Item {
                FocusRing {
                    shown: up.visualFocus
                    controlRadius: SettingsStyle.controlRadius
                }
            }
        }

        Icon {
            Layout.topMargin: 4
            visible: up.visible
            name: "chevron"
            size: 20
            color: Theme.fgTertiary
        }

        Title {
            Layout.fillWidth: true
            text: heading.title
        }

        // A layout, as it leaves no room for what is hidden.
        RowLayout {
            id: slot
        }
    }

    PageHeading {
        id: heading

        readonly property string root: qsTr("Settings")

        title: header.topic !== "" ? header.topic : root
        backLink: header.topic !== "" ? up : null
        onBackClicked: App.navigator.openSettings()
    }
}
