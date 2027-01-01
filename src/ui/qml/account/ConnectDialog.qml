import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// Connects the account to a server or music service by its address, with a name and
// password or the other way in it has. Closing it stops a sign-in still under way.
DialogFrame {
    id: dialog

    required property int service
    required property string serviceName
    required property string iconName

    // Subsonic takes a key instead of a name and password; a compatible server may sign
    // in through the browser.
    readonly property bool hasKey: service === SourceModeViewModel.Subsonic
    readonly property bool hasBrowser: service === SourceModeViewModel.CompatibleServer
    property bool otherWay: false
    readonly property bool usesKey: hasKey && otherWay
    readonly property bool usesBrowser: hasBrowser && otherWay
    readonly property bool busy: App.source.signingIn || App.source.checkingServer

    function submit() {
        if (busy)
            return
        if (usesKey)
            App.source.connectWithKey(service, addressField.text, keyField.text)
        else if (usesBrowser)
            App.source.connectInBrowser(addressField.text)
        else
            App.source.connectWithPassword(service, addressField.text, nameField.text, passwordField.text)
    }

    function switchWay() {
        App.source.clearSignInError()
        otherWay = !otherWay
        const next = usesKey ? keyField : usesBrowser ? addressField : nameField
        next.takeFocus()
    }

    onAboutToShow: App.source.clearSignInError()
    onOpened: {
        if (App.source.service === service)
            addressField.text = App.source.serverAddress
        addressField.takeFocus()
    }
    onClosed: {
        if (busy)
            App.source.cancelSignIn()
    }

    Connections {
        target: App.source

        function onSignInFinished() {
            dialog.close()
        }
    }

    contentItem: Item {
        implicitHeight: layout.implicitHeight
        transform: Translate { y: dialog.rise }
        Accessible.role: Accessible.Dialog
        Accessible.name: heading.title

        ColumnLayout {
            id: layout

            anchors.fill: parent
            spacing: 16

            RowLayout {
                Layout.fillWidth: true
                Layout.bottomMargin: 4
                spacing: 14

                Rectangle {
                    Layout.preferredWidth: 40
                    Layout.preferredHeight: 40
                    radius: 8
                    color: Theme.neutral

                    Icon {
                        anchors.centerIn: parent
                        name: dialog.iconName
                        size: SettingsStyle.iconSize
                        color: SettingsStyle.title
                    }
                }

                DialogHeading {
                    id: heading

                    Layout.fillWidth: true
                    title: qsTr("Connect %1").arg(dialog.serviceName)
                }
            }

            DialogField {
                id: addressField

                Layout.fillWidth: true
                label: qsTr("Server address")
                placeholderText: "music.example.com"
                readOnly: dialog.busy
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
                onAccepted: dialog.submit()
            }

            DialogField {
                id: nameField

                Layout.fillWidth: true
                visible: !dialog.otherWay
                label: qsTr("Name")
                readOnly: dialog.busy
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                onAccepted: dialog.submit()
            }

            DialogField {
                id: passwordField

                Layout.fillWidth: true
                visible: !dialog.otherWay
                label: qsTr("Password")
                secret: true
                readOnly: dialog.busy
                inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
                onAccepted: dialog.submit()
            }

            DialogField {
                id: keyField

                Layout.fillWidth: true
                visible: dialog.usesKey
                label: qsTr("API key")
                secret: true
                readOnly: dialog.busy
                inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
                onAccepted: dialog.submit()
            }

            AppText {
                Layout.fillWidth: true
                visible: text !== ""
                text: dialog.usesBrowser && App.source.signingIn ? qsTr("Finish signing in with your browser")
                                                                 : App.source.signInError
                font: Theme.errorText
                color: App.source.signInError !== "" ? Theme.danger : Theme.fgSecondary
                wrapMode: Text.Wrap
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 8
                spacing: 8

                DialogButton {
                    Layout.leftMargin: -leftPadding
                    visible: dialog.hasKey || dialog.hasBrowser
                    enabled: !dialog.busy
                    text: !dialog.otherWay ? (dialog.hasKey ? qsTr("Use an API key") : qsTr("Use the browser instead"))
                                           : qsTr("Use a password instead")
                    onClicked: dialog.switchWay()
                }

                Item {
                    Layout.fillWidth: true
                }

                DialogButton {
                    text: qsTr("Cancel")
                    onClicked: dialog.close()
                }

                DialogButton {
                    kind: DialogButton.Primary
                    busy: dialog.busy
                    busyText: qsTr("Connecting to %1").arg(dialog.serviceName)
                    text: qsTr("Connect")
                    onClicked: dialog.submit()
                }
            }
        }
    }
}
