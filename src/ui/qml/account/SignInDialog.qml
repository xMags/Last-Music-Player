pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import QtQuick.Templates as T
import LastMusicPlayer

// The browser sign-in over the whole window (auth-gate.ts; auth.css): an
// always-dark stage with a record sleeve, the record spinning behind it and
// a tonearm that swings onto it, then a line for help. The sleeve holds the
// title, tagline, the platforms, a waveform, any error, the light button
// and the status line. This app also runs without an account, so there is a
// way on without one under the sleeve; the button
// opens the browser, and while the browser is open it reads "Open the
// browser again" and starts a fresh sign-in. A sign-in that succeeds
// switches to Account mode and closes it.
T.Popup {
    id: dialog

    // Whether it opens at the fields for a server of the user's own.
    property bool startsAtServer: App.source.customServer

    // The gate's fixed colours (auth.css 40-48).
    readonly property color ground: "#0E1416"
    readonly property color sleeve: "#00505E"
    readonly property color ink: "#F4F1EA"
    readonly property color inkSoft: "#DCEBEE"
    readonly property color label: "#CDE7EC"
    readonly property color muted: "#B8C4C6"
    readonly property color link: "#A7EDFF"
    readonly property color accent: "#F0806A"

    readonly property bool waiting: App.source.signingIn
    // Signing in to a server the user chose by address instead of Magneto,
    // in the browser or, with usePassword, with a name and password.
    property bool ownServer: false
    property bool usePassword: false
    readonly property bool busy: App.source.signingIn || App.source.checkingServer
    // The browser and password switch shows unless the chosen server is
    // known to offer only one of them.
    readonly property bool canSwitchMethod: !App.source.customServer
        || (App.source.serverBrowserSignIn && App.source.serverPasswordSignIn)

    function submitSignIn() {
        if (!dialog.ownServer)
            App.source.beginSignIn()
        else if (dialog.usePassword)
            App.source.signInToServerWithPassword(addressField.text, nameField.text, passwordField.text)
        else
            App.source.signInToServer(addressField.text)
    }

    function showOwnServer(shown) {
        if (App.source.signingIn)
            App.source.cancelSignIn()
        App.source.clearSignInError()
        if (!shown)
            App.source.useBuiltInServer()
        dialog.ownServer = shown
        dialog.usePassword = shown && App.source.customServer && !App.source.serverBrowserSignIn
        if (shown)
            addressField.forceActiveFocus()
    }

    // A field on the sleeve: 46px, a faint dark face and a light edge.
    component SleeveField: T.TextField {
        id: field

        implicitHeight: 46
        leftPadding: 14
        rightPadding: 14
        horizontalAlignment: Direction.mirrored ? TextInput.AlignLeft : undefined
        verticalAlignment: TextInput.AlignVCenter
        font.family: Theme.signInTagline.family
        font.pixelSize: 15
        color: dialog.ink
        selectionColor: Qt.rgba(240 / 255, 128 / 255, 106 / 255, 0.45)
        selectedTextColor: dialog.ink
        enabled: !dialog.busy
        onAccepted: dialog.submitSignIn()

        background: Rectangle {
            radius: 6
            color: Qt.rgba(14 / 255, 20 / 255, 22 / 255, 0.35)
            border.width: 1
            border.color: field.activeFocus ? dialog.link : Qt.rgba(244 / 255, 241 / 255, 234 / 255, 0.28)
        }
    }

    // The quieter button beside the sleeve's: outlined, on the dark stage.
    component StageButton: T.Button {
        id: stageButton

        implicitWidth: stageButtonText.implicitWidth + 2 * 24
        implicitHeight: 46
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus

        HoverHandler {
            cursorShape: Qt.PointingHandCursor
        }

        contentItem: AppText {
            id: stageButtonText

            text: stageButton.text
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.family: Theme.signInButton.family
            font.weight: Theme.signInButton.weight
            font.pixelSize: 15
            color: dialog.ink
        }

        background: Rectangle {
            radius: 6
            color: stageButton.hovered ? Qt.rgba(244 / 255, 241 / 255, 234 / 255, 0.1) : "transparent"
            border.width: 1
            border.color: Qt.rgba(244 / 255, 241 / 255, 234 / 255, stageButton.hovered ? 0.6 : 0.4)

            FocusRing {
                shown: stageButton.visualFocus
                controlRadius: 6
                offset: 3
            }
        }
    }

    // A small label above a sleeve field.
    component SleeveLabel: AppText {
        font: Theme.signInLabel
        color: dialog.label
    }

    // A text link on the sleeve, reachable by keyboard.
    component SleeveLink: T.AbstractButton {
        id: link

        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        implicitWidth: linkText.implicitWidth
        implicitHeight: linkText.implicitHeight + 8

        HoverHandler {
            cursorShape: Qt.PointingHandCursor
        }

        contentItem: AppText {
            id: linkText

            text: link.text
            verticalAlignment: Text.AlignVCenter
            font.family: Theme.signInHelp.family
            font.pixelSize: 14
            font.weight: Font.DemiBold
            color: link.hovered ? "white" : dialog.link
        }

        background: FocusRing {
            shown: link.visualFocus
            controlRadius: 4
            offset: 3
        }
    }
    // At 860px or less the record rises above a full-width sleeve (auth.css
    // 589-683). A short window shows the deck smaller, and scrolls before its
    // words become too small to read.
    readonly property bool compact: width <= 860
    readonly property real deckWidth: compact ? Math.min(342, width - 48) : 800
    readonly property real smallestDeckScale: 0.7
    readonly property real stageMargin: 48
    readonly property real stageSpacing: compact ? 28 : 36
    readonly property real deckRoom: height - 2 * stageMargin - onward.height - stageSpacing
    // The help line and the space above it.
    readonly property real helpRoom: 100
    readonly property real deckScale: Math.max(smallestDeckScale,
        Math.min(1, (width - 48) / deckWidth, deckRoom / (deckContent.height + helpRoom)))

    parent: T.Overlay.overlay
    x: 0
    y: 0
    width: parent ? parent.width : 800
    height: parent ? parent.height : 640
    padding: 0
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape

    onAboutToShow: {
        App.source.clearSignInError()
        if (App.source.customServer && !dialog.startsAtServer)
            App.source.useBuiltInServer()
        dialog.ownServer = dialog.startsAtServer
        dialog.usePassword = App.source.customServer && !App.source.serverBrowserSignIn
        dialog.playEntrance()
    }

    // The record slides out, the sleeve rises and the tonearm swings onto
    // the grooves each time the screen opens; with motion off every part
    // simply rests in its place.
    function playEntrance() {
        slideIn.stop()
        armIn.stop()
        riseIn.stop()
        if (Motion.reduced) {
            slideShift.x = 0
            slideShift.y = 0
            slideTurn.angle = 0
            arm.opacity = 1
            armTurn.angle = dialog.compact ? 35 : 17
            sleeveBox.opacity = 1
            rise.y = 0
            return
        }
        arm.opacity = 0
        sleeveBox.opacity = 0
        rise.y = 18
        slideIn.start()
        armIn.start()
        riseIn.start()
    }
    // Closing while the browser is open stops waiting for it.
    onClosed: {
        if (App.source.signingIn)
            App.source.cancelSignIn()
    }

    Connections {
        target: App.source

        function onSignInFinished() {
            dialog.close()
        }
    }

    T.Overlay.modal: Item {}

    exit: PopupExit {}
    enter: Transition {
        enabled: !Motion.reduced

        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Motion.modal; easing: Motion.standard }
    }

    // .auth-stage: radial-gradient(60% 55% at 50% 45%, #15262A, ground 70%).
    background: Rectangle {
        color: dialog.ground

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: dialog.width * 0.5
                    centerY: dialog.height * 0.45
                    centerRadius: Math.max(dialog.width * 0.6, dialog.height * 0.55)
                    focalX: centerX
                    focalY: centerY
                    GradientStop { position: 0; color: "#15262A" }
                    GradientStop { position: 0.7; color: dialog.ground }
                }
                PathRectangle { width: dialog.width; height: dialog.height }
            }
        }
    }

    contentItem: Item {
        // The window's own buttons, which this screen would cover. Only while it
        // is open: a strip that isn't shown would report them in the wrong place.
        Loader {
            width: parent.width
            z: 5
            active: dialog.visible && App.windowChrome.custom
            sourceComponent: TitleStrip {
                onDark: true
            }
        }

        Flickable {
            id: stageScroll

            anchors.fill: parent
            contentHeight: Math.max(height, stage.height + 2 * dialog.stageMargin)
            interactive: contentHeight > height
            boundsBehavior: Flickable.StopAtBounds

            WheelScroll { flickable: stageScroll }

            // The deck (36px above the help line), centred.
            Column {
                id: stage

                anchors.centerIn: parent
                spacing: dialog.stageSpacing * dialog.deckScale

                Item {
                    id: deck

                    anchors.horizontalCenter: parent.horizontalCenter
                    width: dialog.deckWidth * dialog.deckScale
                    height: deckContent.height * dialog.deckScale

                    Item {
                        id: deckContent

                        width: dialog.deckWidth
                        height: dialog.compact ? sleeveBox.y + sleeveBox.height : sleeveBox.height + 40
                        transform: Scale { xScale: dialog.deckScale; yScale: dialog.deckScale }

                        HoverHandler {
                            id: deckHover
                        }

                        // The record: 470px at (250, 25), sliding in from behind the
                        // sleeve, spinning (faster while signing in); pulled 18px out
                        // while the deck is hovered.
                        Item {
                            id: recordSlot

                            readonly property real size: dialog.compact ? 300 : 470

                            x: dialog.compact ? dialog.deckWidth / 2 - 150 : 250
                            y: dialog.compact ? 0 : 25
                            width: 470
                            height: 470

                            transform: [
                                Rotation { id: slideTurn; origin.x: 235; origin.y: 235; angle: 0 },
                                Translate { id: slideShift; x: 0; y: 0 },
                                Scale { xScale: recordSlot.size / 470; yScale: recordSlot.size / 470 }
                            ]

                            SequentialAnimation {
                                id: slideIn

                                // auth-record-slide from the left, or auth-record-rise from below.
                                PropertyAction { target: slideShift; property: "x"; value: dialog.compact ? 0 : -200 }
                                PropertyAction { target: slideShift; property: "y"; value: dialog.compact ? 160 * 470 / 300 : 0 }
                                PropertyAction { target: slideTurn; property: "angle"; value: -60 }
                                PauseAnimation { duration: 350 }
                                ParallelAnimation {
                                    NumberAnimation { target: slideShift; property: "x"; to: 0; duration: 1200; easing.type: Easing.Bezier; easing.bezierCurve: [0.2, 0.8, 0.2, 1, 1, 1] }
                                    NumberAnimation { target: slideShift; property: "y"; to: 0; duration: 1200; easing.type: Easing.Bezier; easing.bezierCurve: [0.2, 0.8, 0.2, 1, 1, 1] }
                                    NumberAnimation { target: slideTurn; property: "angle"; to: 0; duration: 1200; easing.type: Easing.Bezier; easing.bezierCurve: [0.2, 0.8, 0.2, 1, 1, 1] }
                                }
                            }

                            Item {
                                anchors.fill: parent
                                x: deckHover.hovered && !Motion.reduced && !dialog.compact ? 18 : 0

                                Behavior on x {
                                    enabled: !Motion.reduced
                                    NumberAnimation { duration: 600; easing.type: Easing.Bezier; easing.bezierCurve: [0.2, 0.8, 0.2, 1, 1, 1] }
                                }

                                BoxShadow {
                                    anchors.fill: record
                                    radius: width / 2
                                    layers: Theme.shadowSignInRecord
                                }

                                Item {
                                    id: record

                                    width: parent.width
                                    height: parent.height

                                    RotationAnimation on rotation {
                                        from: 0
                                        to: 360
                                        duration: dialog.waiting ? 2400 : 8000
                                        loops: Animation.Infinite
                                        running: dialog.visible && !Motion.reduced && !Motion.ambientHeld
                                    }

                                    // The grooves, the gaps between the tracks and the rim.
                                    Shape {
                                        anchors.fill: parent
                                        preferredRendererType: Shape.CurveRenderer

                                        ShapePath {
                                            strokeColor: "transparent"
                                            fillGradient: RadialGradient {
                                                centerX: 235
                                                centerY: 235
                                                centerRadius: 235
                                                focalX: 235
                                                focalY: 235
                                                GradientStop { position: 0; color: "#141414" }
                                                GradientStop { position: 0.475; color: "#141414" }
                                                GradientStop { position: 0.4751; color: "#050505" }
                                                GradientStop { position: 0.483; color: "#050505" }
                                                GradientStop { position: 0.4831; color: "#131313" }
                                                GradientStop { position: 0.6; color: "#131313" }
                                                GradientStop { position: 0.6001; color: "#050505" }
                                                GradientStop { position: 0.608; color: "#050505" }
                                                GradientStop { position: 0.6081; color: "#131313" }
                                                GradientStop { position: 0.74; color: "#131313" }
                                                GradientStop { position: 0.7401; color: "#050505" }
                                                GradientStop { position: 0.748; color: "#050505" }
                                                GradientStop { position: 0.7481; color: "#131313" }
                                                GradientStop { position: 0.965; color: "#131313" }
                                                GradientStop { position: 0.9651; color: "#0A0A0A" }
                                                GradientStop { position: 1; color: "#0A0A0A" }
                                            }
                                            PathAngleArc { centerX: 235; centerY: 235; radiusX: 235; radiusY: 235; sweepAngle: 360 }
                                        }
                                    }

                                    // The dead wax and the label: LAST MUSIC, the hole, VOL. 01 · 33⅓.
                                    Rectangle {
                                        x: 470 * 0.3
                                        y: 470 * 0.3
                                        width: 470 * 0.4
                                        height: width
                                        radius: width / 2
                                        color: "#0B0B0B"

                                        Rectangle {
                                            anchors.centerIn: parent
                                            width: parent.width * 0.86
                                            height: width
                                            radius: width / 2
                                            color: dialog.accent
                                            border.width: 5
                                            border.color: Qt.tint(dialog.accent, Qt.rgba(14 / 255, 20 / 255, 22 / 255, 0.18))

                                            Column {
                                                anchors.centerIn: parent
                                                spacing: 7

                                                AppText {
                                                    anchors.horizontalCenter: parent.horizontalCenter
                                                    text: "LAST MUSIC"
                                                    font: Theme.signInRecordName
                                                    color: dialog.ground
                                                }

                                                Rectangle {
                                                    anchors.horizontalCenter: parent.horizontalCenter
                                                    width: 12
                                                    height: 12
                                                    radius: 6
                                                    color: dialog.ground
                                                }

                                                AppText {
                                                    anchors.horizontalCenter: parent.horizontalCenter
                                                    text: "VOL. 01 · 33⅓"
                                                    font: Theme.signInRecordVol
                                                    color: dialog.ground
                                                }
                                            }
                                        }
                                    }
                                }

                                // The light stays still while the record turns under it.
                                Shape {
                                    anchors.fill: parent
                                    preferredRendererType: Shape.CurveRenderer

                                    ShapePath {
                                        strokeColor: "transparent"
                                        fillGradient: ConicalGradient {
                                            centerX: 235
                                            centerY: 235
                                            angle: 90 - 25
                                            GradientStop { position: 0; color: "transparent" }
                                            GradientStop { position: 30 / 360; color: "transparent" }
                                            GradientStop { position: 50 / 360; color: Qt.rgba(1, 1, 1, 0.09) }
                                            GradientStop { position: 72 / 360; color: "transparent" }
                                            GradientStop { position: 210 / 360; color: "transparent" }
                                            GradientStop { position: 230 / 360; color: Qt.rgba(1, 1, 1, 0.06) }
                                            GradientStop { position: 252 / 360; color: "transparent" }
                                            GradientStop { position: 1; color: "transparent" }
                                        }
                                        PathAngleArc { centerX: 235; centerY: 235; radiusX: 235; radiusY: 235; sweepAngle: 360 }
                                    }
                                }
                            }
                        }

                        // The tonearm turns about the base's centre: it rests beside
                        // the record, lifts, swings across and lowers onto the
                        // outer grooves once the record is out.
                        Item {
                            id: arm

                            x: dialog.compact ? dialog.deckWidth - 12 - 4 : 767
                            y: dialog.compact ? -30 - 40 : 22
                            z: 3
                            width: 8
                            height: 300
                            opacity: Motion.reduced ? 1 : 0

                            transform: [
                                Scale { origin.x: 4; origin.y: 40; xScale: dialog.compact ? 0.45 : 1; yScale: dialog.compact ? 0.45 : 1 },
                                Rotation { id: armTurn; origin.x: 4; origin.y: 40; angle: dialog.compact ? 35 : 17 }
                            ]

                            SequentialAnimation {
                                id: armIn

                                PropertyAction { target: armTurn; property: "angle"; value: dialog.compact ? -6 : -4 }
                                PauseAnimation { duration: 300 }
                                NumberAnimation { target: arm; property: "opacity"; to: 1; duration: 500 }
                                PauseAnimation { duration: 800 + 440 }
                                ParallelAnimation {
                                    NumberAnimation { target: armTurn; property: "angle"; to: dialog.compact ? 35 : 17; duration: 1120; easing.type: Easing.Bezier; easing.bezierCurve: [0.45, 0, 0.25, 1, 1, 1] }
                                    SequentialAnimation {
                                        NumberAnimation { target: armBody; property: "scale"; to: 1.025; duration: 200 }
                                        PauseAnimation { duration: 720 }
                                        NumberAnimation { target: armBody; property: "scale"; to: 1; duration: 200 }
                                    }
                                }
                            }

                            Item {
                                id: armBody

                                anchors.fill: parent
                                transformOrigin: Item.TopLeft

                                // The counterweight, the tube, the head and the needle.
                                Rectangle {
                                    x: -7
                                    width: 22
                                    height: 30
                                    radius: 5
                                    gradient: Gradient {
                                        orientation: Gradient.Horizontal
                                        GradientStop { position: 0; color: "#6F797B" }
                                        GradientStop { position: 0.45; color: "#C9D0D2" }
                                        GradientStop { position: 1; color: "#8A9496" }
                                    }
                                }

                                Rectangle {
                                    x: 1
                                    y: 28
                                    width: 6
                                    height: 244
                                    radius: 3
                                    gradient: Gradient {
                                        orientation: Gradient.Horizontal
                                        GradientStop { position: 0; color: "#8A9496" }
                                        GradientStop { position: 0.5; color: "#E6EBEC" }
                                        GradientStop { position: 1; color: "#9AA3A6" }
                                    }
                                }

                                Rectangle {
                                    x: -6
                                    y: 266
                                    width: 20
                                    height: 32
                                    topLeftRadius: 3
                                    topRightRadius: 3
                                    bottomLeftRadius: 5
                                    bottomRightRadius: 5
                                    gradient: Gradient {
                                        orientation: Gradient.Horizontal
                                        GradientStop { position: 0; color: "#3F484B" }
                                        GradientStop { position: 0.5; color: "#6F797B" }
                                        GradientStop { position: 1; color: "#3F484B" }
                                    }
                                }

                                Rectangle {
                                    x: 2
                                    y: 296
                                    width: 4
                                    height: 6
                                    bottomLeftRadius: 2
                                    bottomRightRadius: 2
                                    color: "#C9D0D2"
                                }
                            }
                        }

                        // The arm's base: a 56px metal disc with a dark cap.
                        Rectangle {
                            x: dialog.compact ? dialog.deckWidth - 27 : 743
                            y: dialog.compact ? -45 : 34
                            z: 4
                            width: dialog.compact ? 30 : 56
                            height: width
                            radius: width / 2
                            opacity: arm.opacity
                            gradient: Gradient {
                                GradientStop { position: 0; color: "#DEE4E6" }
                                GradientStop { position: 0.7; color: "#6F797B" }
                            }
                            border.width: 1
                            border.color: Qt.rgba(1, 1, 1, 0.2)

                            Rectangle {
                                anchors.centerIn: parent
                                width: dialog.compact ? 11 : 20
                                height: width
                                radius: width / 2
                                color: "#3F484B"
                            }
                        }

                        // The sleeve: 500px square or more, padded 36px; rises in.
                        Item {
                            id: sleeveBox

                            readonly property real padTop: dialog.compact ? 26 : 36
                            readonly property real padSide: dialog.compact ? 24 : 36

                            y: dialog.compact ? 150 : 20
                            z: 2
                            width: dialog.compact ? dialog.deckWidth : 500
                            height: Math.max(dialog.compact ? 0 : 500, sleeveColumn.implicitHeight + padTop + padSide)
                            opacity: Motion.reduced ? 1 : 0

                            transform: Translate { id: rise; y: Motion.reduced ? 0 : 18 }

                            ParallelAnimation {
                                id: riseIn

                                NumberAnimation { target: sleeveBox; property: "opacity"; to: 1; duration: 700; easing.type: Easing.Bezier; easing.bezierCurve: [0.2, 0.8, 0.2, 1, 1, 1] }
                                NumberAnimation { target: rise; property: "y"; to: 0; duration: 700; easing.type: Easing.Bezier; easing.bezierCurve: [0.2, 0.8, 0.2, 1, 1, 1] }
                            }

                            BoxShadow {
                                anchors.fill: parent
                                layers: Theme.shadowSignInSleeve
                            }

                            Rectangle {
                                anchors.fill: parent
                                color: dialog.sleeve

                                // The 1px light edge along the top (inset 0 1px 0).
                                Rectangle {
                                    width: parent.width
                                    height: 1
                                    color: Qt.rgba(1, 1, 1, 0.08)
                                }
                            }

                            ColumnLayout {
                                id: sleeveColumn

                                x: sleeveBox.padSide
                                y: sleeveBox.padTop
                                width: parent.width - 2 * sleeveBox.padSide
                                height: parent.height - sleeveBox.padTop - sleeveBox.padSide
                                spacing: 0

                                // .auth-meta: VOL. 01 and LOSSLESS.
                                RowLayout {
                                    Layout.fillWidth: true

                                    AppText {
                                        Layout.fillWidth: true
                                        text: "VOL. 01"
                                        font: Theme.signInMeta
                                        color: dialog.label
                                    }

                                    AppText {
                                        text: dialog.ownServer ? qsTr("YOUR SERVER") : "LOSSLESS"
                                        font: Theme.signInMeta
                                        color: dialog.label
                                    }
                                }

                                AppText {
                                    Layout.fillWidth: true
                                    Layout.topMargin: dialog.compact ? 26 : 40
                                    text: "LAST <font color=\"" + dialog.accent + "\">MUSIC</font>"
                                    textFormat: Text.StyledText
                                    font: Theme.signInTitle
                                    lineHeight: Theme.lineHeightSignInTitle
                                    lineHeightMode: Text.FixedHeight
                                    color: dialog.ink
                                    fontSizeMode: Text.HorizontalFit
                                    minimumPixelSize: 28
                                }

                                AppText {
                                    Layout.fillWidth: true
                                    Layout.topMargin: dialog.compact ? 12 : 14
                                    text: dialog.ownServer ? qsTr("Your library, from your own server.")
                                                           : qsTr("Your library, synced across every platform.")
                                    font.family: Theme.signInTagline.family
                                    font.weight: Theme.signInTagline.weight
                                    font.pixelSize: dialog.compact ? 14 : 15
                                    lineHeight: Theme.lineHeightSignInTagline
                                    lineHeightMode: Text.FixedHeight
                                    color: dialog.inkSoft
                                    wrapMode: Text.Wrap
                                }

                                // The chosen server's address, then on the password
                                // side its name and password.
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.topMargin: dialog.compact ? 18 : 24
                                    visible: dialog.ownServer
                                    spacing: 10

                                    SleeveLabel {
                                        text: qsTr("SERVER ADDRESS")
                                    }

                                    SleeveField {
                                        id: addressField

                                        Layout.fillWidth: true
                                        text: App.source.serverAddress
                                        inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
                                        Accessible.name: qsTr("Server address")
                                    }

                                    GridLayout {
                                        Layout.fillWidth: true
                                        Layout.topMargin: 8
                                        visible: dialog.usePassword
                                        columns: dialog.compact ? 1 : 2
                                        columnSpacing: 12
                                        rowSpacing: 10

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            Layout.preferredWidth: 1
                                            spacing: 10

                                            SleeveLabel {
                                                text: qsTr("NAME")
                                            }

                                            SleeveField {
                                                id: nameField

                                                Layout.fillWidth: true
                                                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                                                Accessible.name: qsTr("Name")
                                            }
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            Layout.preferredWidth: 1
                                            spacing: 10

                                            SleeveLabel {
                                                text: qsTr("PASSWORD")
                                            }

                                            SleeveField {
                                                id: passwordField

                                                Layout.fillWidth: true
                                                echoMode: TextInput.Password
                                                inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
                                                Accessible.name: qsTr("Password")
                                            }
                                        }
                                    }
                                }

                                // .auth-platforms: four 38px outlined tiles.
                                GridLayout {
                                    visible: !dialog.ownServer
                                    Layout.fillWidth: true
                                    Layout.topMargin: dialog.compact ? 12 : 14
                                    columns: 4
                                    columnSpacing: dialog.compact ? 6 : 8

                                    Repeater {
                                        model: [
                                            { name: "Windows", path: "M2 2h9.5v9.5H2zM12.5 2H22v9.5h-9.5zM2 12.5h9.5V22H2zM12.5 12.5H22V22h-9.5z", stroke: false },
                                            { name: "Web", path: "M22 12a10 10 0 1 1-20 0a10 10 0 1 1 20 0M12 2a14.5 14.5 0 0 0 0 20 14.5 14.5 0 0 0 0-20M2 12h20", stroke: true },
                                            { name: "Android", path: "M 17.6 9.48l 1.84 -3.18c .16 -.31 .04 -.69 -.26 -.85a .637 .637 0 0 0 -.83 .22l -1.88 3.24a 11.463 11.463 0 0 0 -8.94 0L 5.65 5.67a .643 .643 0 0 0 -.87 -.2c -.28 .18 -.37 .54 -.22 .83L 6.4 9.48A 10.78 10.78 0 0 0 1 18h 22a 10.78 10.78 0 0 0 -5.4 -8.52zM 7 15.25a 1.25 1.25 0 1 1 0 -2.5 1.25 1.25 0 0 1 0 2.5zm 10 0a 1.25 1.25 0 1 1 0 -2.5 1.25 1.25 0 0 1 0 2.5z", stroke: false },
                                            { name: "Discord", path: "M 20.317 4.3698a 19.7913 19.7913 0 0 0 -4.8851 -1.5152 .0741 .0741 0 0 0 -.0785 .0371c -.211 .3753 -.4447 .8648 -.6083 1.2495 -1.8447 -.2762 -3.68 -.2762 -5.4868 0 -.1636 -.3933 -.4058 -.8742 -.6177 -1.2495a .077 .077 0 0 0 -.0785 -.037 19.7363 19.7363 0 0 0 -4.8852 1.515 .0699 .0699 0 0 0 -.0321 .0277C .5334 9.0458 -.319 13.5799 .0992 18.0578a .0824 .0824 0 0 0 .0312 .0561c 2.0528 1.5076 4.0413 2.4228 5.9929 3.0294a .0777 .0777 0 0 0 .0842 -.0276c .4616 -.6304 .8731 -1.2952 1.226 -1.9942a .076 .076 0 0 0 -.0416 -.1057c -.6528 -.2476 -1.2743 -.5495 -1.8722 -.8923a .077 .077 0 0 1 -.0076 -.1277c .1258 -.0943 .2517 -.1923 .3718 -.2914a .0743 .0743 0 0 1 .0776 -.0105c 3.9278 1.7933 8.18 1.7933 12.0614 0a .0739 .0739 0 0 1 .0785 .0095c .1202 .099 .246 .1981 .3728 .2924a .077 .077 0 0 1 -.0066 .1276 12.2986 12.2986 0 0 1 -1.873 .8914 .0766 .0766 0 0 0 -.0407 .1067c .3604 .698 .7719 1.3628 1.225 1.9932a .076 .076 0 0 0 .0842 .0286c 1.961 -.6067 3.9495 -1.5219 6.0023 -3.0294a .077 .077 0 0 0 .0313 -.0552c .5004 -5.177 -.8382 -9.6739 -3.5485 -13.6604a .061 .061 0 0 0 -.0312 -.0286zM 8.02 15.3312c -1.1825 0 -2.1569 -1.0857 -2.1569 -2.419 0 -1.3332 .9555 -2.4189 2.157 -2.4189 1.2108 0 2.1757 1.0952 2.1568 2.419 0 1.3332 -.9555 2.4189 -2.1569 2.4189zm 7.9748 0c -1.1825 0 -2.1569 -1.0857 -2.1569 -2.419 0 -1.3332 .9554 -2.4189 2.1569 -2.4189 1.2108 0 2.1757 1.0952 2.1568 2.419 0 1.3332 -.946 2.4189 -2.1568 2.4189Z", stroke: false }
                                        ]

                                        Rectangle {
                                            id: platform

                                            required property var modelData

                                            Layout.fillWidth: true
                                            implicitHeight: dialog.compact ? 56 : 38
                                            radius: 6
                                            color: "transparent"
                                            border.width: 1
                                            border.color: Qt.rgba(244 / 255, 241 / 255, 234 / 255, 0.22)

                                            // Compact: the mark above the name, 11px.
                                            Grid {
                                                anchors.centerIn: parent
                                                columns: dialog.compact ? 1 : 2
                                                spacing: dialog.compact ? 5 : 8
                                                horizontalItemAlignment: Grid.AlignHCenter
                                                verticalItemAlignment: Grid.AlignVCenter

                                                Shape {
                                                    width: 16
                                                    height: 16
                                                    preferredRendererType: Shape.CurveRenderer

                                                    ShapePath {
                                                        scale: Qt.size(16 / 24, 16 / 24)
                                                        strokeColor: platform.modelData.stroke ? dialog.ink : "transparent"
                                                        // The 24px icon's 2px stroke at 16px (scale moves points only).
                                                        strokeWidth: platform.modelData.stroke ? 2 * 16 / 24 : 0
                                                        fillColor: platform.modelData.stroke ? "transparent" : dialog.ink
                                                        fillRule: ShapePath.OddEvenFill
                                                        capStyle: ShapePath.RoundCap
                                                        joinStyle: ShapePath.RoundJoin
                                                        PathSvg { path: platform.modelData.path }
                                                    }
                                                }

                                                AppText {
                                                    text: platform.modelData.name
                                                    font.family: Theme.signInPlatform.family
                                                    font.weight: Theme.signInPlatform.weight
                                                    font.pixelSize: dialog.compact ? 11 : 13
                                                    color: dialog.ink
                                                }
                                            }
                                        }
                                    }
                                }

                                // .auth-wave: 48 bars on a dashed line, the first 17 in
                                // the accent, the playhead between; each bar pulses.
                                Item {
                                    id: wave

                                    visible: !(dialog.ownServer && dialog.usePassword)
                                    Layout.fillWidth: true
                                    Layout.topMargin: dialog.compact ? 22 : 30
                                    implicitHeight: dialog.compact ? 44 : 56

                                    readonly property var bars: [14, 29, 21, 50, 25, 71, 39, 18, 46, 86, 32, 21, 61, 39, 25, 79, 46, 18, 29, 57, 96, 36, 18, 54,
                                        82, 29, 43, 21, 68, 32, 50, 18, 39, 89, 57, 25, 36, 75, 21, 46, 64, 29, 18, 43, 32, 54, 21, 14]
                                    readonly property int played: 17

                                    Row {
                                        anchors.centerIn: parent
                                        width: parent.width
                                        height: parent.height
                                        id: barRow

                                        // A song's waveform: it runs as the seek bar does.
                                        LayoutMirroring.enabled: false
                                        readonly property real barWidth: dialog.compact ? 3 : 4

                                        spacing: (width - barWidth * 48) / 47
                                        z: 1

                                        Repeater {
                                            model: 48

                                            Rectangle {
                                                id: bar

                                                required property int index

                                                anchors.verticalCenter: parent.verticalCenter
                                                width: barRow.barWidth
                                                height: wave.height * wave.bars[bar.index] / 100
                                                radius: 2
                                                color: bar.index < 17 ? dialog.accent : Qt.rgba(244 / 255, 241 / 255, 234 / 255, 0.42)
                                                transform: Scale { id: pulse; origin.y: bar.height / 2; yScale: 1 }

                                                // auth-pulse: 1.6s, from half to full height and back,
                                                // each bar's start spread out.
                                                SequentialAnimation {
                                                    running: dialog.visible && !Motion.reduced && !Motion.ambientHeld
                                                    loops: Animation.Infinite

                                                    PauseAnimation { duration: (bar.index * 137) % 1600 }
                                                    SequentialAnimation {
                                                        loops: Animation.Infinite
                                                        NumberAnimation { target: pulse; property: "yScale"; from: 0.5; to: 1; duration: 1600; easing.type: Easing.InOutQuad }
                                                        NumberAnimation { target: pulse; property: "yScale"; from: 1; to: 0.5; duration: 1600; easing.type: Easing.InOutQuad }
                                                    }
                                                }
                                            }
                                        }
                                    }

                                    // The dashed line.
                                    Shape {
                                        anchors.fill: parent

                                        ShapePath {
                                            strokeColor: Qt.rgba(244 / 255, 241 / 255, 234 / 255, 0.3)
                                            strokeWidth: 1
                                            strokeStyle: ShapePath.DashLine
                                            dashPattern: [3, 3]
                                            fillColor: "transparent"
                                            startX: 0
                                            startY: wave.height / 2
                                            PathLine { x: wave.width; y: wave.height / 2 }
                                        }
                                    }

                                    // .auth-wave-head: a 12px dot with a 4px halo
                                    // around it (box-shadow 0 0 0 4px), drawn as a
                                    // larger disc because a border falls inside.
                                    Rectangle {
                                        id: waveHead

                                        readonly property real dot: dialog.compact ? 10 : 12
                                        readonly property real halo: dialog.compact ? 3 : 4

                                        z: 2
                                        x: parent.width * (17 - 0.5) / 48 - width / 2
                                        y: wave.height / 2 - height / 2
                                        width: dot + 2 * halo
                                        height: width
                                        radius: width / 2
                                        color: Qt.rgba(244 / 255, 241 / 255, 234 / 255, 0.18)

                                        Rectangle {
                                            anchors.centerIn: parent
                                            width: waveHead.dot
                                            height: width
                                            radius: width / 2
                                            color: dialog.ink
                                        }
                                    }
                                }

                                // .auth-err
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.topMargin: 18
                                    visible: App.source.signInError !== ""
                                    implicitHeight: errorRow.implicitHeight + 2 * 10
                                    radius: 6
                                    color: Qt.rgba(14 / 255, 20 / 255, 22 / 255, 0.5)

                                    RowLayout {
                                        id: errorRow

                                        x: 12
                                        y: 10
                                        width: parent.width - 2 * 12
                                        spacing: 10

                                        Icon {
                                            Layout.alignment: Qt.AlignTop
                                            Layout.topMargin: 1
                                            name: "alert"
                                            size: 16
                                            color: "#FF9F87"
                                        }

                                        AppText {
                                            Layout.fillWidth: true
                                            text: App.source.signInError
                                            font: Theme.signInError
                                            lineHeight: Theme.lineHeightSignInError
                                            lineHeightMode: Text.FixedHeight
                                            color: "#FFE1DA"
                                            wrapMode: Text.Wrap
                                        }
                                    }
                                }

                                // .auth-btn
                                T.Button {
                                    id: submit

                                    Layout.fillWidth: true
                                    Layout.topMargin: dialog.compact ? 22 : 30
                                    implicitHeight: dialog.compact ? 54 : 56
                                    hoverEnabled: true
                                    focusPolicy: Qt.StrongFocus
                                    // BUTTON_TEXT.magneto: idle, then "Open Magneto again"
                                    // while the browser is open.
                                    text: {
                                        if (!dialog.ownServer)
                                            return dialog.waiting ? qsTr("Open Magneto again") : qsTr("Continue with Magneto Account")
                                        if (dialog.usePassword)
                                            return dialog.busy ? qsTr("Signing in…") : qsTr("Sign in")
                                        if (App.source.checkingServer)
                                            return qsTr("Checking server…")
                                        return dialog.waiting ? qsTr("Open the browser again") : qsTr("Continue in browser")
                                    }
                                    enabled: !(dialog.ownServer && App.source.checkingServer)
                                             && !(dialog.ownServer && dialog.usePassword && dialog.busy)

                                    onClicked: dialog.submitSignIn()

                                    HoverHandler {
                                        cursorShape: Qt.PointingHandCursor
                                    }

                                    transform: Translate { y: submit.down ? 1 : 0 }

                                    background: Item {
                                        BoxShadow {
                                            anchors.fill: parent
                                            visible: submit.hovered && !submit.down
                                            radius: 6
                                            layers: Theme.shadowSignInButton
                                        }

                                        Rectangle {
                                            anchors.fill: parent
                                            radius: 6
                                            color: submit.hovered ? "white" : dialog.ink

                                            FocusRing {
                                                shown: submit.visualFocus
                                                controlRadius: 6
                                                offset: 3
                                            }
                                        }
                                    }

                                    contentItem: Item {
                                        id: buttonFace

                                        readonly property int arrowRoom: 2 * (arrow.width + arrow.anchors.rightMargin + 8)

                                        // The service's mark 12px before the words, the pair centred.
                                        Row {
                                            id: markAndWords

                                            readonly property real markRoom: mark.visible ? mark.width + spacing : 0

                                            anchors.centerIn: parent
                                            spacing: 12

                                            Image {
                                                id: mark

                                                visible: !dialog.ownServer
                                                anchors.verticalCenter: parent.verticalCenter
                                                width: 24
                                                height: 22
                                                source: "qrc:/qt/qml/LastMusicPlayer/account/SignInServiceMark.png"
                                                sourceSize: Qt.size(48, 44)
                                                fillMode: Image.PreserveAspectFit
                                                smooth: true
                                            }

                                            AppText {
                                                id: words

                                                anchors.verticalCenter: parent.verticalCenter
                                                width: Math.min(Math.ceil(implicitWidth),
                                                                buttonFace.width - markAndWords.markRoom - 2 * 10)
                                                text: submit.text
                                                font: Theme.signInButton
                                                // Long words in a narrow window get smaller.
                                                fontSizeMode: Text.HorizontalFit
                                                minimumPixelSize: 11
                                                color: dialog.ground
                                            }
                                        }

                                        // .auth-btn-arrow: an arrow up and to the
                                        // right (M7 17 17 7, M8 7h9v9 on 24), 18px.
                                        // Left out where the words need its room.
                                        Shape {
                                            id: arrow

                                            visible: !(dialog.ownServer && dialog.usePassword)
                                                     && markAndWords.width + buttonFace.arrowRoom <= buttonFace.width
                                            anchors.right: parent.right
                                            anchors.rightMargin: dialog.compact ? 16 : 18
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: 18
                                            height: 18
                                            preferredRendererType: Shape.CurveRenderer
                                            transform: [
                                                Translate {
                                                    x: submit.hovered ? 2 : 0
                                                    y: submit.hovered ? -2 : 0
                                                },
                                                Scale {
                                                    origin.x: 9
                                                    xScale: Direction.mirrored ? -1 : 1
                                                }
                                            ]

                                            ShapePath {
                                                strokeColor: dialog.ground
                                                strokeWidth: 2 * 18 / 24
                                                fillColor: "transparent"
                                                capStyle: ShapePath.RoundCap
                                                joinStyle: ShapePath.RoundJoin
                                                scale: Qt.size(18 / 24, 18 / 24)
                                                PathSvg { path: "M7 17 17 7M8 7h9v9" }
                                            }
                                        }
                                    }
                                }

                                // Your own server, the other sign-in on it, or back to Magneto:
                                // side by side, or one below the other in a narrow window.
                                Grid {
                                    Layout.alignment: Qt.AlignHCenter
                                    Layout.topMargin: dialog.compact ? 12 : 14
                                    columns: dialog.compact ? 1 : 3
                                    horizontalItemAlignment: Grid.AlignHCenter
                                    verticalItemAlignment: Grid.AlignVCenter
                                    spacing: 10

                                    SleeveLink {
                                        visible: !dialog.ownServer
                                        text: qsTr("Sign in with your own server")
                                        onClicked: dialog.showOwnServer(true)
                                    }

                                    SleeveLink {
                                        visible: dialog.ownServer && dialog.canSwitchMethod
                                        text: dialog.usePassword ? qsTr("Use the browser instead") : qsTr("Use a password instead")
                                        onClicked: {
                                            if (App.source.signingIn)
                                                App.source.cancelSignIn()
                                            App.source.clearSignInError()
                                            dialog.usePassword = !dialog.usePassword
                                            if (dialog.usePassword)
                                                nameField.forceActiveFocus()
                                        }
                                    }

                                    AppText {
                                        visible: dialog.ownServer && dialog.canSwitchMethod && !dialog.compact
                                        text: "·"
                                        font.pixelSize: 14
                                        color: dialog.muted
                                    }

                                    SleeveLink {
                                        visible: dialog.ownServer
                                        text: qsTr("Continue with Magneto Account")
                                        onClicked: dialog.showOwnServer(false)
                                    }
                                }

                                Item { Layout.fillHeight: true }

                                // .auth-meta-foot: the status (blinking while signing
                                // in) and the copyright, 20px above, 11px. In a narrow window
                                // the copyright gives way to a long status.
                                RowLayout {
                                    id: foot

                                    Layout.fillWidth: true
                                    Layout.topMargin: dialog.compact ? 16 : 20
                                    spacing: dialog.compact ? 6 : 8

                                    Rectangle {
                                        id: statusDot

                                        Layout.preferredWidth: dialog.compact ? 6 : 7
                                        Layout.preferredHeight: Layout.preferredWidth
                                        radius: Layout.preferredWidth / 2
                                        color: dialog.waiting ? dialog.accent : dialog.label

                                        SequentialAnimation on opacity {
                                            running: dialog.waiting && !Motion.reduced && !Motion.ambientHeld
                                            loops: Animation.Infinite
                                            NumberAnimation { to: 0.25; duration: 600; easing.type: Easing.InOutQuad }
                                            NumberAnimation { to: 1; duration: 600; easing.type: Easing.InOutQuad }
                                            onStopped: statusDot.opacity = 1
                                        }
                                    }

                                    AppText {
                                        id: status

                                        Layout.fillWidth: true
                                        text: {
                                            if (dialog.waiting && !(dialog.ownServer && dialog.usePassword))
                                                return qsTr("WAITING ON BROWSER")
                                            if (dialog.ownServer)
                                                return dialog.busy ? qsTr("SIGNING IN") : qsTr("SELF-HOSTED")
                                            return qsTr("INVITE ONLY")
                                        }
                                        font: Theme.signInLabel
                                        color: dialog.label
                                    }

                                    AppText {
                                        visible: statusDot.width + status.implicitWidth + implicitWidth
                                                 + 3 * foot.spacing <= foot.width
                                        text: "© LAST PROJECTS 2026"
                                        font: Theme.signInLabel
                                        color: dialog.label
                                    }
                                }
                            }
                        }
                    }
                }

                // On to the app without an account.
                StageButton {
                    id: onward

                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Continue without an account")
                    onClicked: dialog.close()
                }

                // .auth-help: 14px at 1.55, muted, at most 460px.
                AppText {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(460, dialog.width - 48)
                    horizontalAlignment: Text.AlignHCenter
                    text: dialog.ownServer ? qsTr("Your server's owner can send you an invite.")
                                           : qsTr("Need help signing in? <a href=\"https://magnetofx.com/\">Contact Last Music Support</a>")
                    textFormat: Text.StyledText
                    linkColor: dialog.link
                    font.family: Theme.signInHelp.family
                    font.pixelSize: dialog.compact ? 13 : 14
                    color: dialog.muted
                    wrapMode: Text.Wrap
                    onLinkActivated: link => Qt.openUrlExternally(link)

                    HoverHandler {
                        cursorShape: parent.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
                    }
                }
            }
        }
    }
}
