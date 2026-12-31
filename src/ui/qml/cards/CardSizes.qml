pragma Singleton

import QtQuick

// How wide covers are, in rows and in grids alike. A larger page shows more of them, and
// larger ones: five of about 210 in a window of 1500, six of about 260 over a whole screen.
QtObject {
    // The least width of a cover where `room` is there for a row of them.
    function leastWidth(room: real): int {
        return Math.round(100 + 0.08 * room)
    }
}
