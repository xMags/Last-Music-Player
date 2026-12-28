import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The search box (.search-bar, styles.css 431-473): a 44px rounded field with
// a search icon, the field and the keyboard shortcut chip. The border turns
// accent while the field has focus. With text in it, an × clears it all at
// once and stands where the shortcut chip was.
//
// `queryEdited` fires on every change. `queryCommitted` fires once typing has
// paused for Motion.searchCommitDelay, or at once on Enter; `submitted` only
// on Enter. Deciding what a query is worth searching for is the caller's job.
//
// A page that takes only the committed query binds `query`, not `text`: `text`
// would write the query back over the letters typed since.
//
// With `clickOpens` a click does not put the caret here: the box only emits
// `clicked`, for a box that stands in for a search held elsewhere (Home's
// box, which opens Browse). Keyboard focus and typing still work.
FocusScope {
    id: root

    property alias text: input.text
    // What the page searches for. Taken into the field when it changes by
    // other means than the typing here.
    property string query: ""
    property string placeholderText: ""
    property string shortcutHint: ""
    property bool clickOpens: false
    // On a coloured ground: see-through, with white text.
    property bool glass: false

    readonly property color ink: glass && !Theme.highContrast ? "white" : Theme.fg
    readonly property color quietInk: glass && !Theme.highContrast ? Qt.rgba(1, 1, 1, 0.92) : Theme.fgTertiary

    onQueryChanged: {
        if (query.trim() === input.text.trim())
            return
        commitTimer.stop()
        input.text = query
    }

    signal queryEdited(string text)
    signal clicked()
    signal queryCommitted(string text)
    signal submitted(string text)

    // Empties the field and says so, as typing it away would, then leaves
    // the caret in it.
    function clear() {
        commitTimer.stop()
        input.clear()
        root.queryEdited("")
        root.queryCommitted("")
        input.forceActiveFocus()
    }

    // Puts the caret in the field (Ctrl+K), with the text selected.
    function focusField() {
        input.forceActiveFocus(Qt.ShortcutFocusReason)
        input.selectAll()
    }

    // Puts the caret after the text (typing handed over from Home's box).
    function focusAtEnd() {
        input.forceActiveFocus(Qt.OtherFocusReason)
        input.cursorPosition = input.text.length
    }

    implicitWidth: 784
    implicitHeight: 44

    Timer {
        id: commitTimer

        interval: Motion.searchCommitDelay
        onTriggered: root.queryCommitted(input.text)
    }

    BoxShadow {
        anchors.fill: parent
        visible: !root.glass
        layers: Theme.shadow
        radius: frame.radius
    }

    GlassBox {
        anchors.fill: parent
        visible: root.glass
        lit: input.activeFocus || pointer.hovered
        focused: input.activeFocus
    }

    HoverHandler {
        id: pointer

        enabled: root.glass
    }

    Rectangle {
        id: frame

        anchors.fill: parent
        visible: !root.glass
        radius: Theme.radiusXl
        color: Theme.surface
        border.width: 1
        border.color: input.activeFocus ? Theme.accentColor : Theme.strokeStrong

        Behavior on border.color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.chipFade; easing: Motion.ease }
        }
    }

    // padding: 0 14px 0 18px; gap: 12px
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: root.glass ? 14 : 18
        anchors.rightMargin: 14
        spacing: 12

        Icon {
            name: "browse"
            size: 15
            color: root.quietInk
        }

        TextInput {
            id: input

            Layout.fillWidth: true
            focus: true
            font: Theme.searchInput
            color: root.ink
            selectionColor: root.glass ? Qt.alpha(root.ink, 0.3) : Theme.accentSoft2
            selectedTextColor: root.ink
            clip: true
            horizontalAlignment: Direction.mirrored ? TextInput.AlignLeft : undefined
            verticalAlignment: TextInput.AlignVCenter
            Accessible.role: Accessible.EditableText
            Accessible.name: root.placeholderText

            onTextEdited: {
                root.queryEdited(text)
                commitTimer.restart()
            }
            onAccepted: {
                commitTimer.stop()
                root.queryCommitted(text)
                root.submitted(text)
            }

            AppText {
                anchors.fill: parent
                verticalAlignment: Text.AlignVCenter
                text: root.placeholderText
                font: input.font
                color: root.quietInk
                elide: Text.ElideRight
                visible: input.text.length === 0
            }
        }

        IconButton {
            objectName: "clearButton"
            visible: input.text.length > 0
            implicitWidth: 28
            implicitHeight: 28
            shape: root.glass ? IconButton.Overlay : IconButton.Round
            iconName: "close"
            iconSize: 14
            focusPolicy: Qt.NoFocus
            Accessible.name: qsTr("Clear search")
            onClicked: root.clear()
        }

        // .kbd-chip: 24px high, padding 0 8px.
        Rectangle {
            visible: root.shortcutHint !== "" && input.text.length === 0
            implicitWidth: hint.implicitWidth + 16
            implicitHeight: 24
            radius: Theme.radiusSm
            color: "transparent"
            border.width: 1
            border.color: Theme.strokeStrong

            AppText {
                id: hint

                anchors.centerIn: parent
                text: root.shortcutHint
                font: Theme.shortcutLabel
                color: Theme.fgTertiary
            }
        }
    }

    // Above the field, so the field never takes the press (a TapHandler
    // around it never sees one: TextInput accepts it first).
    MouseArea {
        anchors.fill: parent
        enabled: root.clickOpens
        cursorShape: Qt.IBeamCursor
        onClicked: root.clicked()
    }
}
