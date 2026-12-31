pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// A question with Cancel and a confirm button, which closes it and reports
// `confirmed`. With `choices` it has a button for each answer instead.
DialogFrame {
    id: dialog

    property string title: ""
    property string description: ""
    property string confirmLabel: qsTr("OK")
    property string cancelLabel: qsTr("Cancel")
    // Confirming deletes something or signs out.
    property bool danger: false
    // More than one answer, the main one first.
    property list<string> choices: []

    signal confirmed()
    signal choiceMade(int index)

    onOpened: {
        const main = choices.length > 0 ? choiceButtons.itemAt(0) : confirmButton
        main.forceActiveFocus(Qt.TabFocusReason)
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

            ColumnLayout {
                Layout.fillWidth: true
                Layout.topMargin: 24
                visible: dialog.choices.length > 0
                spacing: 10

                Repeater {
                    id: choiceButtons

                    model: dialog.choices

                    DialogButton {
                        required property int index
                        required property string modelData

                        Layout.fillWidth: true
                        kind: index === 0 ? DialogButton.Primary : DialogButton.Neutral
                        text: modelData
                        onClicked: {
                            dialog.close()
                            dialog.choiceMade(index)
                        }
                    }
                }

                DialogButton {
                    Layout.fillWidth: true
                    text: dialog.cancelLabel
                    onClicked: dialog.close()
                }
            }

            RowLayout {
                Layout.topMargin: 24
                Layout.alignment: Qt.AlignRight
                visible: dialog.choices.length === 0
                spacing: 8

                DialogButton {
                    text: dialog.cancelLabel
                    onClicked: dialog.close()
                }

                DialogButton {
                    id: confirmButton

                    kind: dialog.danger ? DialogButton.Danger : DialogButton.Primary
                    text: dialog.confirmLabel
                    onClicked: {
                        dialog.close()
                        dialog.confirmed()
                    }
                }
            }
        }
    }
}
