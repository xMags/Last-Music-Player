import QtQuick
import LastMusicPlayer

// A line of text on its way: exactly as tall as a line in `font`, with a bar
// where the letters will stand. Line height and padding are set as on the
// text it stands for. Sweeps on its own.
AppText {
    id: line

    property real barWidth: 160
    property bool strong: false

    text: " "
    Accessible.ignored: true

    Skeleton {
        readonly property real slack: line.width - width

        x: line.horizontalAlignment === Text.AlignHCenter ? slack / 2 : Direction.place(0, width, line.width)
        y: line.topPadding + (line.height - line.topPadding - line.bottomPadding - height) / 2
        width: Math.min(line.barWidth, line.width)
        height: Math.round(line.requestedPixelSize * 0.75)
        radius: height / 2
        strong: line.strong
        sweep: true
    }
}
