import QtQuick
import QtQuick.Shapes
import LastMusicPlayer

// The welcome flow over the whole window (App.welcome): the languages the listener listens
// to, then the artists to follow. A new account must finish it.
Rectangle {
    id: flow

    readonly property real columnWidth: Math.min(width - 2 * 32, 880)
    readonly property string step: App.welcome.step

    color: Theme.page

    onStepChanged: {
        body.contentY = 0
        turn.restart()
    }
    // The region's name and the suggested group need the region list.
    Component.onCompleted: App.regionLanguages.refresh()

    // The region changes the suggested group.
    Connections {
        target: App.regionLanguages

        function onRegionsChanged() {
            App.welcome.regroup()
        }
    }

    // Swallows clicks so nothing behind the flow reacts.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
    }

    // A breath of the accent behind the title: a circle squeezed to a wide ellipse.
    Shape {
        id: glow

        readonly property real reach: flow.width * 0.9
        readonly property color wash: Theme.mixSrgb(Theme.accentColor, "transparent", 0.13)

        x: Direction.place(flow.width * 0.22 - reach, width, flow.width)
        y: -340
        width: 2 * reach
        height: 2 * reach
        visible: !Theme.highContrast
        preferredRendererType: Shape.CurveRenderer
        transform: Scale { yScale: 340 / Math.max(1, glow.reach) }

        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: glow.reach
                centerY: glow.reach
                centerRadius: glow.reach
                focalX: glow.reach
                focalY: glow.reach
                GradientStop { position: 0; color: glow.wash }
                GradientStop { position: 1; color: Qt.alpha(glow.wash, 0) }
            }

            PathRectangle { width: glow.width; height: glow.height }
        }
    }

    WelcomeHead {
        id: head

        x: 32
        y: (App.windowChrome.custom ? Theme.titleBarHeight : 0) + 14
        width: parent.width - 2 * 32
    }

    Flickable {
        id: body

        y: head.y + head.height + 8
        width: parent.width
        height: foot.y - y
        contentHeight: column.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        AppScrollBar.vertical: AppScrollBar {}

        WheelScroll { flickable: body }

        Column {
            id: column

            x: (body.width - width) / 2
            width: flow.columnWidth
            topPadding: 20
            bottomPadding: 36

            transform: Translate { id: shift }

            AppText {
                width: parent.width
                text: App.welcome.title
                font: Theme.viewTitle
                color: Theme.fg
                wrapMode: Text.Wrap
                Accessible.role: Accessible.Heading
            }

            AppText {
                width: parent.width
                topPadding: 4
                bottomPadding: 22
                text: App.welcome.subtitle
                font: Theme.welcomeStepSub
                color: Theme.fgSecondary
                wrapMode: Text.Wrap
            }

            WelcomeLanguages {
                width: parent.width
                visible: flow.step === "languages"
            }

            WelcomeArtists {
                width: parent.width
                visible: flow.step === "artists"
            }
        }
    }

    // A step comes in from the side it lies on.
    ParallelAnimation {
        id: turn

        NumberAnimation {
            target: column
            property: "opacity"
            from: Motion.reduced ? 1 : 0
            to: 1
            duration: 320
            easing: Motion.standard
        }

        NumberAnimation {
            target: shift
            property: "x"
            from: Motion.reduced ? 0 : (flow.step === "artists") === Direction.mirrored ? -18 : 18
            to: 0
            duration: 320
            easing: Motion.standard
        }
    }

    WelcomeFoot {
        id: foot

        anchors.bottom: parent.bottom
        width: parent.width
        columnWidth: flow.columnWidth
    }
}
