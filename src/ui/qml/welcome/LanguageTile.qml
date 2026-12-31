import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A language to pick: its own first letter on a small tile, its name and what it calls
// itself. Picked, it takes the accent and the letter turns into a check.
T.AbstractButton {
    id: tile

    // {code, name, nativeName, sign, selected}
    required property var language
    readonly property bool chosen: language.selected

    implicitHeight: 68
    leftPadding: 12
    rightPadding: 12
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    scale: down && !Motion.reduced ? 0.98 : 1
    checked: chosen
    Accessible.name: language.name
    Accessible.checkable: true
    // The button writes its own `checkable` here; it is one all the same.
    Accessible.onCheckableChanged: Accessible.checkable = true
    Accessible.checked: chosen
    onClicked: App.welcome.toggleLanguage(tile.language.code)

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    Behavior on scale {
        NumberAnimation { duration: Motion.chipFade; easing: Motion.ease }
    }

    contentItem: Item {
        Rectangle {
            id: sign

            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: 44
            height: 44
            radius: Theme.radiusMd
            color: tile.chosen ? Theme.accentColor : Theme.mixSrgb(Theme.fg, "transparent", 0.07)

            ColorFade on color {}

            AppText {
                anchors.centerIn: parent
                text: tile.language.sign
                font: Theme.welcomeSign
                color: Theme.fg
                opacity: tile.chosen ? 0 : 1

                Behavior on opacity {
                    enabled: !Motion.reduced
                    NumberAnimation { duration: Motion.controlFade }
                }
            }

            Icon {
                anchors.centerIn: parent
                name: "check"
                size: 20
                color: Theme.accentInk
                scale: tile.chosen ? 1 : 0

                Behavior on scale {
                    enabled: !Motion.reduced
                    NumberAnimation { duration: 220; easing.type: Easing.OutBack }
                }
            }
        }

        Column {
            anchors.left: sign.right
            anchors.leftMargin: 12
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2

            AppText {
                width: parent.width
                text: tile.language.name
                font: Theme.welcomeLanguage
                color: Theme.fg
                elide: Text.ElideRight
            }

            AppText {
                width: parent.width
                visible: text !== ""
                text: tile.language.nativeName
                font: Theme.welcomeLanguageNative
                color: Theme.fgSecondary
                elide: Text.ElideRight
            }
        }
    }

    background: ButtonSurface {
        radius: Theme.radiusLg
        color: tile.chosen ? Theme.mixSrgb(Theme.accentColor, Theme.surface, 0.09) : Theme.surface
        border.width: tile.chosen ? 1.5 : 1
        border.color: tile.chosen ? Theme.accentColor : tile.hovered ? Theme.strokeStrong : Theme.stroke
        focusShown: tile.visualFocus
    }
}
