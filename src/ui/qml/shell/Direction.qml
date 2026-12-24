pragma Singleton

import QtQuick

// Whether the app reads from right to left (Arabic). Main.qml mirrors
// anchors, rows and lists for the whole window; this is for what that leaves
// alone: places worked out by hand, drawings and text.
QtObject {
    readonly property bool mirrored: Application.layoutDirection === Qt.RightToLeft

    // Keeps a line right to left whatever its first word is.
    readonly property string rightToLeftMark: "\u200F"
    // Around a part of a line, so its own direction does not move the others.
    readonly property string isolateStart: "\u2068"
    readonly property string isolateEnd: "\u2069"

    // Where an item `width` wide goes when it stands `x` from the start edge
    // of a `space` wide parent: from the left, or mirrored from the right.
    function place(x: real, width: real, space: real): real {
        return mirrored ? space - width - x : x
    }

    // A link that ends in an arrow ("See all ›"): the arrow points ahead and
    // comes last, also after a Latin word.
    function arrowed(text: string): string {
        return mirrored && text.includes("›") ? rightToLeftMark + text : text
    }

    // A line of parts ("Artist · Album · 3:05"): the parts follow each other
    // from the right, and each keeps its own direction.
    function parts(line: string): string {
        if (!mirrored || !line.includes(" · "))
            return line
        const isolated = line.split(" · ").map(part => isolateStart + part + isolateEnd)
        return rightToLeftMark + isolated.join(" · ")
    }
}
