import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// The text field of a dialog: its label, the box, and a hint that gives way
// to what is wrong with the text.
ColumnLayout {
    id: field

    property string label: ""
    property string hint: ""
    property string error: ""
    property alias text: input.text
    property alias placeholderText: input.placeholderText
    property alias readOnly: input.readOnly
    property alias maximumLength: input.maximumLength
    property alias inputMethodHints: input.inputMethodHints
    property bool secret: false
    // For screen readers, which get no name for a password field.
    readonly property string spokenHelp: secret ? label + ". " + message.text : message.text

    signal edited()
    signal accepted()

    function takeFocus() {
        input.forceActiveFocus(Qt.TabFocusReason)
        input.selectAll()
    }

    spacing: 6
    onSpokenHelpChanged: input.Accessible.description = spokenHelp

    AppText {
        Layout.fillWidth: true
        text: field.label
        font: Theme.chipLabel
        color: Theme.fg
        horizontalAlignment: Text.AlignLeft
        Accessible.ignored: true
    }

    T.TextField {
        id: input

        Layout.fillWidth: true
        implicitHeight: 44
        leftPadding: 14
        rightPadding: 14
        horizontalAlignment: Direction.mirrored ? TextInput.AlignLeft : undefined
        verticalAlignment: TextInput.AlignVCenter
        echoMode: field.secret ? TextInput.Password : TextInput.Normal
        font: Theme.fieldInput
        color: Theme.fg
        placeholderTextColor: Theme.mixSrgb(Theme.fgSecondary, Theme.fgTertiary, 0.6)
        selectionColor: Theme.accentSoft2
        selectedTextColor: Theme.fg
        selectByMouse: true
        Accessible.name: field.label
        // The field itself writes its placeholder there.
        Accessible.onDescriptionChanged: Accessible.description = field.spokenHelp
        onTextEdited: field.edited()
        onAccepted: field.accepted()

        // The template doesn't draw it.
        AppText {
            anchors.fill: parent
            anchors.leftMargin: input.leftPadding
            anchors.rightMargin: input.rightPadding
            visible: input.length === 0
            text: input.placeholderText
            font: input.font
            color: input.placeholderTextColor
            horizontalAlignment: Text.AlignLeft
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            Accessible.ignored: true
        }

        background: Rectangle {
            radius: 10
            color: Theme.surfaceAlt
            border.width: input.activeFocus ? 2 : 1
            border.color: field.error !== "" ? Theme.danger
                : input.activeFocus ? Theme.accentColor : Theme.strokeStrong
        }
    }

    AppText {
        id: message

        Layout.fillWidth: true
        visible: text !== ""
        text: field.error !== "" ? field.error : field.hint
        font: Theme.errorText
        color: field.error !== "" ? Theme.danger : Theme.fgSecondary
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap
    }
}
