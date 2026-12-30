pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The lyrics of the playing song (App.lyrics; views/queue.ts 834-975 and
// the .lyrics-* rules of styles.css 1994-2015, 2288-2310). Synced lines
// follow playback: the playing line lights up (in full screen word by word) and
// rests a little above the middle, from the moment the panel shows, while the
// others fade towards the top and bottom. A reader who scrolls away is left alone for a
// few seconds, then taken back to the playing line; clicking a line seeks
// there and follows at once. While paused the reader is never moved. Plain
// lyrics read as text; a song without lyrics, an instrumental and a failed
// request show a centred notice, the failure with "Try again". `fullscreen`
// gives the full-screen player's larger lines and its colours.
Item {
    id: panel

    property bool fullscreen: false
    // The size of a synced line in full screen.
    property int fullscreenTextSize: 26

    // Whether the playing line scrolls into view; reading elsewhere stops it.
    property bool follow: true

    readonly property string state: App.lyrics.state
    // How each line is said; only the side panel shows it.
    readonly property list<string> spokenLines: fullscreen ? [] : App.lyricsNotes.spokenLines
    readonly property bool showsSpoken: spokenLines.length > 0
    readonly property color activeColor: fullscreen ? "#ffffff" : Theme.fg
    readonly property color plainColor: fullscreen ? Qt.rgba(1, 1, 1, 0.82) : Theme.fgSecondary
    readonly property color headingColor: fullscreen ? Theme.fullscreenText : Theme.fg
    readonly property color detailColor: fullscreen ? Theme.fullscreenSecondaryText : Theme.fgSecondary

    // The synced lines; their placeholders stand in the same places.
    readonly property int lineTextSize: fullscreen ? fullscreenTextSize : 23
    readonly property real lineSpacing: fullscreen ? 1.2 : 1
    readonly property int linePadding: fullscreen ? Math.round(fullscreenTextSize * 0.72) : 22
    readonly property int lineInset: fullscreen ? 10 : 8
    // The sung line rests at this share of the height, the first one too.
    readonly property real restingShare: 0.38
    readonly property real firstLineTop: height * restingShare - lineTextSize

    // The share of the height that a line fades over.
    readonly property real fadeShare: fullscreen ? 0.24 : 0.12

    // How strongly a line shows with its middle `middle` below the top.
    function strengthAt(middle: real): real {
        const fromEdge = Math.min(middle, panel.height - middle)
        return Math.max(0, Math.min(1, fromEdge / (panel.height * panel.fadeShare)))
    }

    // The lines grow or shrink with it.
    onShowsSpokenChanged: Qt.callLater(panel.centreActive, false)

    // Glides to the playing line, or goes straight to it: when the panel has
    // just opened or changed size there is nothing to glide from.
    function centreActive(glide: bool): void {
        if (!panel.follow || lines.count === 0) {
            return
        }
        scroll.stop()
        const from = lines.contentY
        panel.placeSungLine()
        // The list has worked out where the line belongs; start from where it was.
        const to = lines.contentY
        if (!glide || Motion.reduced || from === to) {
            return
        }
        lines.contentY = from
        scroll.to = to
        scroll.start()
    }

    function showInMiddle(index: int): void {
        lines.positionViewAtIndex(index, ListView.Center)
        // A line not made yet lands at the top, as the list does not know
        // of the lines above it until it is laid out.
        lines.forceLayout()
        lines.positionViewAtIndex(index, ListView.Center)
    }

    // The sung line, or the dots of the wait before one, comes to rest above the middle.
    function placeSungLine(): void {
        // Only the full screen shows the dots.
        const waiting = panel.fullscreen ? App.lyrics.waitingLine : -1
        const index = Math.max(0, waiting >= 0 ? waiting : App.lyrics.activeLine)
        panel.showInMiddle(index)
        const line = lines.itemAtIndex(index)
        const middle = (line as FullscreenLyricsLine)?.focusMiddle ?? (line as LyricsRailLine)?.focusMiddle
        if (line && middle !== undefined)
            lines.contentY = line.y + middle - panel.height * panel.restingShare
    }

    function choose(index: int): void {
        resume.stop()
        panel.follow = true
        App.lyrics.seekToLine(index)
        // The playing line itself: nothing else would bring it back.
        panel.centreActive(true)
    }

    // The reader moved the lyrics on their own.
    function leaveToReader(): void {
        panel.follow = false
        scroll.stop()
        resume.restart()
    }

    Timer {
        id: resume

        // Keeps waiting while the song is paused or the reader is dragging.
        interval: panel.fullscreen ? 3000 : 4000
        repeat: true
        onTriggered: {
            if (!App.playerBar.playing || lines.moving) {
                return
            }
            resume.stop()
            panel.follow = true
            panel.centreActive(true)
        }
    }

    Connections {
        target: App.lyrics

        function onActiveLineChanged(): void {
            panel.centreActive(true)
        }

        function onChanged(): void {
            if (App.lyrics.state !== "synced") {
                resume.stop()
                panel.follow = true
            }
        }
    }

    // Synced lines on their way: a bar in the place of each (.lm-skeleton-lyrics).
    component PendingLines: SkeletonGroup {
        id: pendingLines

        implicitHeight: bars.implicitHeight
        loading: false
        swept: !panel.fullscreen
        bandColor: Theme.surface

        // As tall as a line of the lyrics.
        AppText {
            id: sample

            visible: false
            text: " "
            font.family: Theme.body.family
            font.pixelSize: panel.lineTextSize
            lineHeight: panel.lineSpacing
        }

        Column {
            id: bars

            width: parent.width

            Repeater {
                // How much of the width each bar takes.
                model: [0.86, 0.7, 0.8, 0.58, 0.74, 0.64]

                Item {
                    id: pendingLine

                    required property real modelData

                    width: bars.width
                    height: sample.implicitHeight + panel.linePadding

                    Skeleton {
                        x: Direction.place(panel.lineInset, width, pendingLine.width)
                        anchors.verticalCenter: parent.verticalCenter
                        width: (pendingLine.width - 2 * panel.lineInset) * pendingLine.modelData
                        height: Math.round(panel.lineTextSize * 0.75)
                        radius: height / 2
                        color: panel.fullscreen ? Theme.fullscreenSkeleton : Theme.skeleton
                    }
                }
            }
        }
    }

    // What shows while there are no synced lines: the loading bars, the plain
    // lyrics or a centred notice. `minimum` is the room it fills at least,
    // so a notice is centred in it.
    component StateBody: Item {
        id: body

        property real minimum: 0

        implicitHeight: Math.max(body.minimum,
                                 panel.state === "plain" ? 28 + (panel.showsSpoken ? spokenText.implicitHeight
                                                                                   : plainText.implicitHeight)
                                 : panel.state === "loading" ? 0
                                 : notice.implicitHeight)

        PendingLines {
            y: panel.firstLineTop
            width: parent.width
            visible: panel.state === "loading"
        }

        // Plain lyrics.
        AppText {
            id: plainText

            x: panel.lineInset
            y: 8
            width: parent.width - 2 * x
            visible: panel.state === "plain" && !panel.showsSpoken
            text: App.lyrics.plain
            wrapMode: Text.Wrap
            font.family: Theme.body.family
            font.pixelSize: panel.fullscreen ? 20 : 17
            lineHeight: 1.6
            color: panel.plainColor
        }

        SpokenLyrics {
            id: spokenText

            x: panel.lineInset
            y: 8
            width: parent.width - 2 * x
            visible: panel.state === "plain" && panel.showsSpoken
            textSize: plainText.font.pixelSize
            ink: panel.plainColor
        }

        // A centred notice (.lyrics-state).
        Column {
            id: notice

            anchors.centerIn: parent
            width: Math.min(parent.width - 40, 280)
            spacing: 10
            visible: panel.state === "missing" || panel.state === "instrumental" || panel.state === "failed"
                || panel.state === "unavailable"

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 60
                height: 60
                radius: 30
                color: Qt.alpha(panel.headingColor, 0.12)

                Icon {
                    anchors.centerIn: parent
                    name: panel.state === "failed" ? "wifi-off" : "music-note"
                    size: 26
                    color: panel.headingColor
                }
            }

            Item { width: 1; height: 6 }

            AppText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: panel.state === "failed" ? qsTr("Lyrics didn't load")
                    : panel.state === "unavailable" ? qsTr("Lyrics need an account")
                    : panel.state === "instrumental" ? qsTr("Instrumental")
                    : qsTr("No lyrics for this song")
                font.family: Theme.body.family
                font.pixelSize: 19
                font.weight: Font.ExtraBold
                color: panel.headingColor
                Accessible.role: Accessible.StaticText
            }

            AppText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: panel.state === "failed" ? qsTr("Check your connection and try again.")
                    : panel.state === "unavailable" ? qsTr("Sign in to see lyrics.")
                    : panel.state === "instrumental" ? qsTr("This song has no vocals. Enjoy the music.")
                    : qsTr("We couldn't find lyrics for %1. Enjoy the music.").arg(App.lyrics.songTitle)
                font.family: Theme.body.family
                font.pixelSize: 14
                lineHeight: 1.5
                color: panel.detailColor
            }

            AppButton {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: panel.state === "failed"
                variant: AppButton.Accent
                text: qsTr("Try again")
                onClicked: App.lyrics.retry()
            }
        }
    }

    // Synced lines.
    ListView {
        id: lines

        anchors.fill: parent
        visible: panel.state === "synced"
        clip: true
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Lyrics")
        model: panel.state === "synced" ? App.lyrics.lines : []
        boundsBehavior: Flickable.StopAtBounds
        // Room above the first line and below the last, so either can be
        // the sung one's place.
        topMargin: panel.firstLineTop
        bottomMargin: height * (1 - panel.restingShare)

        onMovementStarted: panel.leaveToReader()
        onMovementEnded: panel.leaveToReader()
        onModelChanged: {
            resume.stop()
            panel.follow = true
            Qt.callLater(panel.centreActive, false)
        }
        // Also the first size it gets, after its tab opens.
        onHeightChanged: Qt.callLater(panel.centreActive, false)
        onWidthChanged: Qt.callLater(panel.centreActive, false)

        // A drag or the wheel: the user reads on their own.
        WheelScroll {
            flickable: lines
            onScrolled: panel.leaveToReader()
        }

        NumberAnimation {
            id: scroll

            target: lines
            property: "contentY"
            duration: 450
            easing.type: panel.fullscreen ? Easing.Bezier : Easing.OutCubic
            // Sets off gently and settles softly, all lines together.
            easing.bezierCurve: [0.2, 0.1, 0.15, 1, 1, 1]
        }

        delegate: panel.fullscreen ? fullscreenLine : railLine
    }

    Component {
        id: railLine

        LyricsRailLine {
            width: ListView.view.width
            opacity: panel.strengthAt(y + height / 2 - ListView.view.contentY)
            textSize: panel.lineTextSize
            padding: panel.linePadding
            inset: panel.lineInset
            spoken: panel.spokenLines[index] ?? ""
            onChosen: panel.choose(index)
        }
    }

    Component {
        id: fullscreenLine

        FullscreenLyricsLine {
            width: ListView.view.width
            opacity: panel.strengthAt(y + height / 2 - ListView.view.contentY)
            textSize: panel.lineTextSize
            lineSpacing: panel.lineSpacing
            padding: panel.linePadding
            inset: panel.lineInset
            onChosen: panel.choose(index)
        }
    }

    // The other states; plain lyrics scroll on their own.
    Flickable {
        id: stateScroll

        anchors.fill: parent
        visible: panel.state !== "synced"
        clip: true
        contentHeight: stateBody.height
        boundsBehavior: Flickable.StopAtBounds

        WheelScroll { flickable: stateScroll }

        StateBody {
            id: stateBody

            width: stateScroll.width
            minimum: stateScroll.height
            height: implicitHeight
        }
    }
}
