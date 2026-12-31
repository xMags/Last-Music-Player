import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

// Opens the menu of the song on the "Jump back in" card: a faint white circle on its silk.
T.Button {
    id: more

    signal menuRequested(Item item, point at)

    implicitHeight: 40
    implicitWidth: implicitHeight
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: qsTr("More options for %1").arg(App.home.heroTitle)
    onClicked: {
        App.home.prepareHeroMenu()
        more.menuRequested(more, Qt.point(Direction.place(0, 0, more.width), more.height + 4))
    }

    ToolTip.visible: hovered
    ToolTip.text: qsTr("More")
    ToolTip.delay: 500

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: "more"
            size: 18
            color: Theme.fullscreenText
        }
    }

    background: ButtonSurface {
        radius: height / 2
        color: Qt.rgba(1, 1, 1, more.hovered ? 0.28 : 0.18)
        fadeDuration: Motion.controlFade
        focusShown: more.visualFocus
    }
}
