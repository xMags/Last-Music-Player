pragma Singleton

import QtQuick
import LastMusicPlayer

// The time all silk and other live pictures move by (LivePicture), so one mix looks the same
// on its card and on its page. It rests while none is on show.
QtObject {
    id: clock

    // How many pictures move now; each counts itself.
    property int moving: 0
    readonly property real seconds: phase.elapsed / 1000

    readonly property AmbientPhase phase: AmbientPhase {
        running: clock.moving > 0 && !Motion.reduced && Motion.windowShown
        held: Motion.ambientHeld
        // The cloth never comes round to its start: it reads `elapsed` alone.
        period: 60000
        stepInterval: Motion.ambientSlowStep
        resume: true
    }
}
