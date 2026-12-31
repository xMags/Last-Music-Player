import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// What every song row of the Library shares: a click plays it; a right click, the Menu key
// and Shift+F10 ask for its menu; it is tinted while it plays or is pointed at, and faded
// when it cannot play. The rows themselves (SongLine, LibrarySongRow) say what they show.
T.AbstractButton {
    id: song

    required property int number
    required property string title
    required property string artist
    required property string durationText
    required property bool liked
    required property bool likeable
    required property bool playing
    required property bool unavailable
    required property string unavailableReason
    required property string sourceKey
    required property string remoteUrl
    required property bool hasFile

    property color restColor: "transparent"
    property real cornerRadius: 0
    // The song's file on this PC is gone.
    readonly property bool fileMissing: (App.missingFiles?.revision ?? 0) > 0 && App.missingFiles.contains(sourceKey)
    readonly property bool cannotPlay: unavailable || fileMissing
    readonly property string cannotPlayReason: fileMissing ? App.missingFiles.reason : unavailableReason
    // A song of the web that is not on this PC, with no network.
    readonly property bool offlineUnplayable: App.connectivity.offline && remoteUrl !== "" && !hasFile
        && App.offline.markRevision >= 0 && App.offline.markOf(remoteUrl).state !== "done"
    readonly property real contentOpacity: cannotPlay ? 0.55 : offlineUnplayable ? 0.45 : 1
    readonly property color titleInk: playing ? Theme.accentColor : Theme.fg

    signal likeRequested()
    signal menuRequested(point at, bool fromKeyboard)

    function requestMenuByKeyboard() {
        song.menuRequested(Qt.point(Direction.place(24, 0, song.width), song.height / 2), true)
    }

    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: qsTr("Play %1 by %2").arg(title).arg(artist)

    Keys.onReturnPressed: song.clicked()
    Keys.onEnterPressed: song.clicked()
    Keys.onMenuPressed: song.requestMenuByKeyboard()
    Keys.onPressed: event => {
        if (event.key !== Qt.Key_F10 || !(event.modifiers & Qt.ShiftModifier))
            return
        song.requestMenuByKeyboard()
        event.accepted = true
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: eventPoint => song.menuRequested(eventPoint.position, false)
    }

    HoverHandler {
        cursorShape: song.cannotPlay ? Qt.ForbiddenCursor : Qt.PointingHandCursor
    }

    background: Rectangle {
        radius: song.cornerRadius
        color: song.playing ? Theme.accentSel : song.restColor

        HoverTint {
            radius: song.cornerRadius
            shown: song.hovered && !song.cannotPlay && !song.playing
        }

        FocusRing {
            shown: song.visualFocus
            controlRadius: song.cornerRadius
            offset: -2 - Theme.focusRingWidth
        }
    }
}
