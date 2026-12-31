import QtQuick
import LastMusicPlayer

// The small search field of the Library's bar and of a page's buttons. What is typed counts once typing has paused,
// or at once on Enter; Escape empties the field, then closes it.
FocusScope {
    id: root

    // What the page is searched for now.
    property string query: ""
    property string placeholderText: ""
    property color ground: Theme.neutral

    signal queryCommitted(string text)
    signal closed()

    function commit() {
        commitTimer.stop()
        root.queryCommitted(input.text)
    }

    onQueryChanged: {
        if (query.trim() !== input.text.trim())
            input.text = query
    }

    implicitWidth: 210
    implicitHeight: 34

    Timer {
        id: commitTimer

        interval: Motion.searchCommitDelay
        onTriggered: root.commit()
    }

    PressOutside {
        field: root
        active: input.activeFocus
        onPressed: root.focus = false
    }

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: root.ground
        border.width: 1
        border.color: input.activeFocus ? Theme.accentColor : Theme.stroke
    }

    TextInput {
        id: input

        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        focus: true
        clip: true
        font: Theme.viewSubtitle
        color: Theme.fg
        selectionColor: Theme.accentSoft2
        selectedTextColor: Theme.fg
        horizontalAlignment: Direction.mirrored ? TextInput.AlignLeft : undefined
        verticalAlignment: TextInput.AlignVCenter
        Accessible.role: Accessible.EditableText
        Accessible.name: root.placeholderText

        onTextEdited: commitTimer.restart()
        onAccepted: root.commit()
        Keys.onEscapePressed: {
            if (input.text === "") {
                root.closed()
                return
            }
            input.clear()
            root.commit()
        }

        AppText {
            anchors.fill: parent
            verticalAlignment: Text.AlignVCenter
            visible: input.text === ""
            text: root.placeholderText
            font: input.font
            color: Theme.fgTertiary
            elide: Text.ElideRight
        }
    }
}
