import QtQuick
import LastMusicPlayer

// A Library page that scrolls as a whole: its parts one below the other inside the page's
// margins.
LibraryPart {
    id: root

    default property alias parts: column.data
    view: flick

    Flickable {
        id: flick

        anchors.fill: parent
        contentHeight: column.y + column.implicitHeight + 60
        boundsBehavior: Flickable.StopAtBounds

        AppScrollBar.vertical: AppScrollBar {
            laneTopMargin: root.topInset
            visible: size < 1
        }

        WheelScroll { flickable: flick }

        Column {
            id: column

            x: Direction.place(Theme.contentGutter, width, flick.width)
            y: root.topInset + 30
            width: flick.width - 2 * Theme.contentGutter - Theme.contentScrollLane
        }
    }
}
