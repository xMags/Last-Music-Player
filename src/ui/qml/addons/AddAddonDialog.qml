pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// Adds an addon in three steps (App.addons.adding): its address, then the
// addon found there and its key, if it needs one, then that it is ready. A
// link says all that at once, so it skips the second step. Opened with
// openForKey it gives
// an addon already in the list another key instead. A step fades into the
// next while the dialog grows or shrinks to it.
DialogFrame {
    id: dialog

    readonly property AddAddonViewModel adding: App.addons.adding
    // Follows adding.step once the step before has faded out.
    property int shownStep: AddAddonViewModel.Address
    property string changedAddonId: ""

    readonly property int fadeOut: 80
    readonly property int resize: 160
    readonly property int fadeIn: 120

    function openForKey(addonId) {
        changedAddonId = addonId
        open()
    }

    function followStep() {
        if (dialog.adding.step === dialog.shownStep || swap.running)
            return
        if (Motion.reduced)
            dialog.showStep()
        else
            swap.start()
    }

    function showStep() {
        dialog.shownStep = dialog.adding.step
        dialog.focusStep()
    }

    function focusStep() {
        if (dialog.shownStep === AddAddonViewModel.Address)
            addressField.takeFocus()
        else if (dialog.shownStep === AddAddonViewModel.Key && dialog.adding.needsKey)
            keyField.takeFocus()
        else if (dialog.shownStep === AddAddonViewModel.Key)
            addButton.forceActiveFocus(Qt.TabFocusReason)
        else
            doneButton.forceActiveFocus(Qt.TabFocusReason)
    }

    onAboutToShow: {
        addressField.text = ""
        keyField.text = ""
        if (dialog.changedAddonId === "")
            dialog.adding.start()
        else
            dialog.adding.startKeyChange(dialog.changedAddonId)
        dialog.shownStep = dialog.adding.step
        steps.opacity = 1
    }
    onOpened: dialog.focusStep()
    onClosed: {
        swap.stop()
        dialog.adding.cancel()
        dialog.changedAddonId = ""
        // A link holds a key too.
        addressField.text = ""
        keyField.text = ""
    }

    Connections {
        target: dialog.adding
        enabled: dialog.visible

        function onChanged() {
            dialog.followStep()
        }

        function onKeyChanged() {
            dialog.close()
        }
    }

    SequentialAnimation {
        id: swap

        // The step may have changed again meanwhile.
        onFinished: dialog.followStep()

        NumberAnimation { target: steps; property: "opacity"; to: 0; duration: dialog.fadeOut }
        ScriptAction { script: dialog.showStep() }
        PauseAnimation { duration: dialog.resize }
        NumberAnimation { target: steps; property: "opacity"; to: 1; duration: dialog.fadeIn }
    }

    component Ability: RowLayout {
        property alias text: abilityText.text

        spacing: 10

        Icon {
            name: "check"
            size: 18
            color: AddonsStyle.ready
        }

        AppText {
            id: abilityText

            Layout.fillWidth: true
            font: Theme.body
            color: Theme.fg
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.Wrap
        }
    }

    contentItem: Item {
        implicitHeight: connection.implicitHeight + 24 + steps.height
        transform: Translate { y: dialog.rise }
        Accessible.role: Accessible.Dialog
        Accessible.name: dialog.adding.changesKey ? qsTr("Change key") : qsTr("Add a playback addon")

        AddonConnection {
            id: connection

            anchors.top: parent.top
            anchors.horizontalCenter: parent.horizontalCenter
            addonName: dialog.adding.addonName
            logo: dialog.adding.addonLogo
            found: dialog.shownStep !== AddAddonViewModel.Address
            connected: dialog.shownStep === AddAddonViewModel.Done
        }

        Item {
            id: steps

            readonly property Item shown: dialog.shownStep === AddAddonViewModel.Address ? addressStep
                : dialog.shownStep === AddAddonViewModel.Key ? keyStep : doneStep

            anchors.top: connection.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.topMargin: 24
            height: shown.implicitHeight

            Behavior on height {
                enabled: dialog.opened && !Motion.reduced
                NumberAnimation { duration: dialog.resize; easing: Motion.easeInOut }
            }

            ColumnLayout {
                id: addressStep

                anchors.left: parent.left
                anchors.right: parent.right
                visible: steps.shown === this
                spacing: 0

                DialogHeading {
                    Layout.fillWidth: true
                    centred: true
                    title: qsTr("Add a playback addon")
                    text: qsTr("For songs, live radio, podcasts or lyrics.")
                }

                DialogField {
                    id: addressField

                    Layout.fillWidth: true
                    Layout.topMargin: 22
                    label: qsTr("Link or address")
                    placeholderText: "http://127.0.0.1:26800"
                    hint: qsTr("Paste your addon's link, or type its address. Only add one you run yourself or trust.")
                    error: addressStep.visible ? dialog.adding.error : ""
                    readOnly: dialog.adding.busy
                    inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
                    onEdited: dialog.adding.clearError()
                    onAccepted: dialog.adding.lookUp(text)
                }

                RowLayout {
                    Layout.alignment: Qt.AlignRight
                    Layout.topMargin: 26
                    spacing: 8

                    DialogButton {
                        text: qsTr("Cancel")
                        onClicked: dialog.close()
                    }

                    DialogButton {
                        kind: DialogButton.Primary
                        busy: addressStep.visible && dialog.adding.busy
                        busyText: qsTr("Checking…")
                        text: qsTr("Continue")
                        onClicked: dialog.adding.lookUp(addressField.text)
                    }
                }
            }

            ColumnLayout {
                id: keyStep

                anchors.left: parent.left
                anchors.right: parent.right
                visible: steps.shown === this
                spacing: 0

                DialogHeading {
                    Layout.fillWidth: true
                    centred: true
                    title: dialog.adding.addonName
                    text: dialog.adding.addonAddress
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: 22
                    implicitHeight: abilities.implicitHeight + 2 * 16
                    radius: 12
                    color: Theme.neutral

                    ColumnLayout {
                        id: abilities

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 18
                        anchors.rightMargin: 18
                        spacing: 10

                        Repeater {
                            model: dialog.adding.addonAbilities

                            Ability {
                                required property string modelData

                                Layout.fillWidth: true
                                text: modelData
                            }
                        }
                    }
                }

                DialogField {
                    id: keyField

                    Layout.fillWidth: true
                    Layout.topMargin: 22
                    visible: dialog.adding.needsKey
                    secret: true
                    label: qsTr("Key")
                    hint: dialog.adding.changesKey ? "" : qsTr("Only add an addon you run yourself or trust.")
                    error: keyStep.visible ? dialog.adding.error : ""
                    readOnly: dialog.adding.busy
                    onEdited: dialog.adding.clearError()
                    onAccepted: dialog.adding.submitKey(text)
                }

                // The key's field says this, or shows what went wrong.
                AppText {
                    Layout.fillWidth: true
                    Layout.topMargin: 16
                    visible: !dialog.adding.needsKey
                    text: keyStep.visible && dialog.adding.error !== "" ? dialog.adding.error
                        : qsTr("Only add an addon you run yourself or trust.")
                    font: Theme.errorText
                    color: dialog.adding.error !== "" ? AddonsStyle.danger : Theme.fgSecondary
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                }

                RowLayout {
                    Layout.alignment: Qt.AlignRight
                    Layout.topMargin: 26
                    spacing: 8

                    DialogButton {
                        text: dialog.adding.changesKey ? qsTr("Cancel") : qsTr("Back")
                        onClicked: {
                            // A key typed for this addon must not reach another.
                            keyField.text = ""
                            if (dialog.adding.changesKey)
                                dialog.close()
                            else
                                dialog.adding.back()
                        }
                    }

                    DialogButton {
                        id: addButton

                        kind: DialogButton.Primary
                        busy: keyStep.visible && dialog.adding.busy
                        busyText: qsTr("Checking…")
                        text: dialog.adding.changesKey ? qsTr("Save key") : qsTr("Add addon")
                        onClicked: dialog.adding.submitKey(keyField.text)
                    }
                }
            }

            ColumnLayout {
                id: doneStep

                anchors.left: parent.left
                anchors.right: parent.right
                visible: steps.shown === this
                spacing: 0

                DialogHeading {
                    Layout.fillWidth: true
                    centred: true
                    title: qsTr("%1 is ready").arg(dialog.adding.addonName)
                    text: dialog.adding.readyText
                }

                DialogButton {
                    id: doneButton

                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 26
                    kind: DialogButton.Primary
                    text: qsTr("Done")
                    onClicked: dialog.close()
                }
            }
        }
    }
}
