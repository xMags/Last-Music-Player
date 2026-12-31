import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// A dialog that asks for one text. `submitted` reports it; the owner then
// calls finish(), or sets `errorText` to say what is wrong. While it works on
// the text it sets `busy`, and nothing closes the dialog. Closing it any other
// way than finish() reports `cancelled`.
DialogFrame {
    id: dialog

    property string title: ""
    property string description: ""
    property string fieldLabel: ""
    property alias placeholderText: field.placeholderText
    property alias text: field.text
    property string submitLabel: qsTr("OK")
    property string busyLabel: ""
    property alias maximumLength: field.maximumLength
    // Submitting deletes something.
    property bool danger: false
    property bool busy: false
    property string errorText: ""
    property bool finished: false

    signal submitted(string value)
    signal cancelled()

    function finish() {
        busy = false
        finished = true
        close()
    }

    function submit() {
        if (busy)
            return
        errorText = ""
        submitted(field.text.trim())
    }

    closePolicy: busy ? T.Popup.NoAutoClose : T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside

    onOpened: {
        finished = false
        errorText = ""
        field.takeFocus()
    }
    onClosed: {
        if (!finished)
            cancelled()
    }

    contentItem: Item {
        implicitHeight: layout.implicitHeight
        transform: Translate { y: dialog.rise }
        Accessible.role: Accessible.Dialog
        Accessible.name: dialog.title

        ColumnLayout {
            id: layout

            anchors.fill: parent
            spacing: 0

            DialogHeading {
                Layout.fillWidth: true
                title: dialog.title
                text: dialog.description
            }

            DialogField {
                id: field

                Layout.fillWidth: true
                Layout.topMargin: 20
                label: dialog.fieldLabel
                error: dialog.errorText
                readOnly: dialog.busy
                onAccepted: dialog.submit()
            }

            RowLayout {
                Layout.topMargin: 24
                Layout.alignment: Qt.AlignRight
                spacing: 8

                DialogButton {
                    text: qsTr("Cancel")
                    enabled: !dialog.busy
                    onClicked: dialog.close()
                }

                DialogButton {
                    kind: dialog.danger ? DialogButton.Danger : DialogButton.Primary
                    busy: dialog.busy
                    busyText: dialog.busyLabel
                    text: dialog.submitLabel
                    onClicked: dialog.submit()
                }
            }
        }
    }
}
