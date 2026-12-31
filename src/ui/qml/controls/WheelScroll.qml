import QtQuick
import LastMusicPlayer

// Mouse-wheel scrolling for a vertical Flickable, ListView or GridView. Qt's
// own wheel handling turns a notch into a short decelerating flick of about
// 72px and averages it with the notches before, which feels slow next to
// other apps. Here a notch moves 100px (scaled by the system's lines-per-notch
// setting, 3 by default). Notches add up while the wheel keeps turning, and the
// view follows them in one motion: it keeps its speed from one notch to the
// next instead of starting anew. At either end the views around it scroll.
// Sideways wheel moves (tilt, Shift) are left to the view.
//
// The mouse then no longer drags the view by its content, as fingers do.
//
// Put it inside the view it scrolls: `WheelScroll { flickable: list }`.
WheelHandler {
    id: handler

    required property Flickable flickable

    // The user scrolled `flickable` with the wheel. The glide animates
    // contentY, which a Flickable does not count as the user moving it (no
    // movementStarted), so views that follow something listen here.
    signal scrolled()
    // Where the current run of notches is heading, in `glide.target`.
    property real destination: 0
    // How quickly the view follows, per second: it is there after about a quarter of a second.
    readonly property real stiffness: 24
    readonly property real notch: 100 * Math.max(1, Application.styleHints.wheelScrollLines) / 3

    // The nearest view around `item` that scrolls (a Flickable, ListView or
    // GridView), or null.
    function outerView(item) {
        for (let up = item.parent; up; up = up.parent) {
            if (up.contentY !== undefined && up.flickableDirection !== undefined)
                return up
        }
        return null
    }

    function topOf(view) {
        return view.originY - view.topMargin
    }

    function bottomOf(view) {
        return Math.max(handler.topOf(view), view.originY + view.contentHeight + view.bottomMargin - view.height)
    }

    // Moves `view` by `pixels` (down when positive) within its limits.
    // False when it is already at that end and not on its way anywhere.
    function scroll(view, pixels) {
        const moving = glide.running && glide.target === view
        const top = handler.topOf(view)
        const bottom = handler.bottomOf(view)
        const from = moving ? handler.destination : view.contentY
        const to = Math.max(top, Math.min(bottom, from + pixels))
        if (to === from && !moving)
            return false
        if (glide.running && !moving) {
            // Another view's run ends where it was heading.
            glide.target.contentY = handler.destination
        }
        handler.destination = to
        if (Motion.reduced) {
            view.contentY = to
            return true
        }
        if (!moving)
            glide.follow(view)
        return true
    }

    target: null

    Component.onCompleted: handler.flickable.acceptedButtons = Qt.NoButton

    onWheel: event => {
        const delta = event.angleDelta.y
        if (delta === 0 || (event.modifiers & Qt.ShiftModifier)) {
            event.accepted = false
            return
        }
        // This view first; at its end, the views around it in turn. Qt's
        // handler does not hand an event it saw on to the next one.
        const pixels = -delta / 120 * handler.notch
        for (let view = handler.flickable; view; view = handler.outerView(view)) {
            if (view.interactive && handler.scroll(view, pixels)) {
                event.accepted = true
                if (view === handler.flickable)
                    handler.scrolled()
                return
            }
        }
        event.accepted = false
    }

    // The view on its way to `destination`, as a spring that never swings past it.
    readonly property FrameAnimation glide: FrameAnimation {
        id: glide

        // A frame that took longer than this moves the view no farther.
        readonly property real longestStep: 1 / 30
        property Flickable target: null
        property real place: 0
        property real speed: 0
        // Where the last step left the view.
        property real leftAt: 0

        function follow(view: Flickable) {
            glide.target = view
            glide.place = view.contentY
            glide.leftAt = view.contentY
            glide.speed = 0
            glide.start()
        }

        // On whole pixels of the screen, where the text of a row stands anyway: a
        // cover beside it would tremble against it.
        function moveTo(place: real) {
            const scale = glide.target.Screen.devicePixelRatio || 1
            glide.target.contentY = Math.round(place * scale) / scale
            glide.leftAt = glide.target.contentY
        }

        onTriggered: {
            // Something else moved the view (a drag, Back, a new page): it has the last word.
            if (!glide.target || Math.abs(glide.target.contentY - glide.leftAt) > 0.5) {
                glide.stop()
                return
            }
            handler.destination = Math.max(handler.topOf(glide.target),
                                           Math.min(handler.bottomOf(glide.target), handler.destination))

            const step = Math.min(glide.frameTime, glide.longestStep)
            const away = glide.place - handler.destination
            const pull = glide.speed + handler.stiffness * away
            const fading = Math.exp(-handler.stiffness * step)
            glide.place = handler.destination + (away + pull * step) * fading
            glide.speed = (glide.speed - handler.stiffness * pull * step) * fading

            if (Math.abs(glide.place - handler.destination) < 0.3 && Math.abs(glide.speed) < 12) {
                glide.stop()
                glide.target.contentY = handler.destination
                return
            }
            glide.moveTo(glide.place)
        }
    }
}
