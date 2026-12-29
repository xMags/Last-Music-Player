pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A synced line in the full-screen player. The light moves through the sung line word by
// word, and each word rises a little as it is sung. A long wait before the line shows
// three dots above it. An empty line, which only ends the singing, takes no room.
Item {
    id: line

    required property int index
    required property string modelData
    required property int textSize
    required property real lineSpacing
    required property int padding
    required property int inset

    readonly property bool empty: line.modelData.trim().length === 0
    readonly property bool waiting: index === App.lyrics.waitingLine
    readonly property bool active: index === App.lyrics.activeLine && App.lyrics.waitingLine < 0

    // The same for every script: the fonts of some, such as Hindi, ask for so little
    // that the marks of two rows touch.
    readonly property real rowHeight: Math.round(line.textSize * 1.33 * line.lineSpacing)

    readonly property real firstBaseline: line.padding / 2 + line.textSize * 1.08

    // How strongly the words show that are not sung: in the sung line, and in the others.
    readonly property real unsungLight: 0.56
    readonly property real quietLight: 0.3
    property real light: line.active ? line.unsungLight : line.quietLight

    readonly property real dotsRoom: Math.round(line.textSize * 1.2) + line.padding
    // 1 while the dots have their room, 0 without them.
    property real dotsShare: line.waiting ? 1 : 0
    // Where the middle of what is sung now, or waited for, comes to rest in this item.
    readonly property real focusMiddle: line.waiting ? line.dotsRoom / 2 : words.height / 2

    signal chosen()

    height: line.dotsRoom * line.dotsShare + words.height

    Behavior on light {
        enabled: !Motion.reduced
        LineChange {}
    }

    Behavior on dotsShare {
        enabled: !Motion.reduced
        LineChange {}
    }

    component LineChange: NumberAnimation {
        duration: 350
        easing.type: Easing.OutCubic
    }

    Loader {
        x: Direction.place(line.inset, width, line.width)
        y: (line.dotsRoom * line.dotsShare - height) / 2
        active: line.dotsShare > 0
        opacity: line.dotsShare
        sourceComponent: LyricsWaitDots {
            textSize: line.textSize
            running: line.waiting
        }
    }

    Rectangle {
        id: words

        y: line.dotsRoom * line.dotsShare
        width: parent.width
        height: line.empty ? 0 : label.implicitHeight + line.padding
        visible: !line.empty
        radius: 10
        color: hover.hovered ? Theme.fullscreenRowHover : "transparent"

        // Drawn as one picture: letters that overlap, as Hindi ones do, would show
        // brighter where see-through white doubles.
        Item {
            id: picture

            anchors.fill: parent
            layer.enabled: true
            layer.smooth: true
            layer.effect: ShaderEffect {
                readonly property size itemSize: Qt.size(picture.width, picture.height)
                readonly property real textLeft: label.x
                // Rows part between the letters: tall ones, as in Hindi, reach above the
                // top of the text.
                readonly property real textTop: line.firstBaseline - line.rowHeight * 0.78
                readonly property real rowHeight: line.rowHeight
                readonly property real wordRow: sweep.row
                readonly property real wordLeft: sweep.wordLeft
                readonly property real wordRight: sweep.wordRight
                // With reduced motion a word lights up whole.
                readonly property real share: Motion.reduced ? Math.ceil(sweep.share) : sweep.share
                readonly property real rightToLeft: sweep.rightToLeft ? 1 : 0
                readonly property real softness: line.textSize * 0.42
                readonly property real lift: label.lift
                readonly property real sungLight: line.active ? 1 : line.light
                readonly property real quietLight: line.light

                fragmentShader: "qrc:/qt/qml/LastMusicPlayer/shaders/lyricsweep.frag.qsb"
            }

            AppText {
                id: label

                // How far a sung word stands up; the words sink back once the line is over.
                property real lift: line.active && !Motion.reduced ? line.textSize * 0.05 : 0

                x: line.inset
                width: parent.width - 2 * x
                y: line.firstBaseline - baselineOffset
                text: line.modelData
                wrapMode: Text.Wrap
                font.family: Theme.body.family
                font.pixelSize: line.textSize
                font.weight: Font.Bold
                lineHeightMode: Text.FixedHeight
                lineHeight: line.rowHeight
                color: "#ffffff"

                Behavior on lift {
                    enabled: !Motion.reduced
                    LineChange {}
                }
            }
        }

        HoverHandler {
            id: hover

            cursorShape: Qt.PointingHandCursor
        }

        TapHandler {
            onTapped: line.chosen()
        }

        Accessible.role: Accessible.Button
        Accessible.name: label.text
        Accessible.onPressAction: line.chosen()
    }

    // Stays where it was when the line is over, while its words sink back.
    LyricSweep {
        id: sweep

        lyrics: App.lyrics
        line: line.index
        text: line.modelData
        font: label.font
        width: label.width
        // Mirrored, all text stands at the right, which the text does not always announce.
        alignedRight: Direction.mirrored || label.effectiveHorizontalAlignment === Text.AlignRight
        onPlaced: line.followSong()
    }

    FrameAnimation {
        running: line.active && App.playerBar.playing && Motion.windowShown
        onTriggered: sweep.follow()
    }

    Connections {
        target: App.lyrics
        enabled: line.active

        function onPositionReported(): void {
            line.followSong()
        }
    }

    onActiveChanged: line.followSong()

    function followSong(): void {
        if (line.active)
            sweep.follow()
    }
}
