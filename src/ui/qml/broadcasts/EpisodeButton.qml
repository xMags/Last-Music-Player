import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// An episode as one button, which plays or pauses it. A right click, the Menu key and
// Shift+F10 ask for its menu, which has everything else.
T.AbstractButton {
    id: button

    required property string title
    required property string podcast
    required property url artworkUrl
    required property string artworkId
    required property string timeText
    required property real progress
    required property bool started
    required property bool played
    required property bool current
    required property bool playing
    required property string remoteUrl

    // The pointer or the keyboard is on it.
    readonly property bool pointedAt: hovered || visualFocus

    signal menuRequested(point at, bool fromKeyboard)

    function requestMenuFromKeyboard() {
        button.menuRequested(Qt.point(Direction.place(24, 0, button.width), button.height / 2), true)
    }

    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: playing ? qsTr("Pause %1").arg(title) : qsTr("Play %1").arg(title)
    Accessible.description: [podcast, timeText].filter(part => part !== "").join(", ")

    Keys.onReturnPressed: button.click()
    Keys.onEnterPressed: button.click()
    Keys.onMenuPressed: button.requestMenuFromKeyboard()
    Keys.onPressed: event => {
        if (event.key === Qt.Key_F10 && (event.modifiers & Qt.ShiftModifier)) {
            button.requestMenuFromKeyboard()
            event.accepted = true
        }
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: eventPoint => button.menuRequested(eventPoint.position, false)
    }
}
