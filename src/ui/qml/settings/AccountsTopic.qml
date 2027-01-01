pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The account in use, the ones to sign in to instead, and those still to come. One at a time:
// the others wait until it is signed out.
SettingsGroup {
    id: topic

    readonly property bool connected: App.source.signedIn
    // Why the last sign-in failed, for the row it was tried from.
    readonly property string failure: !connected && App.source.accountStatusError ? App.source.accountStatus : ""

    readonly property list<QtObject> services: [
        Service {
            kind: SourceModeViewModel.Jellyfin
            name: "Jellyfin"
            line: qsTr("Music from your Jellyfin server")
            iconName: "monitor-play"
        },
        Service {
            kind: SourceModeViewModel.Subsonic
            name: "Subsonic"
            line: qsTr("Navidrome and other Subsonic servers")
            iconName: "waveform"
        },
        Service {
            kind: SourceModeViewModel.CompatibleServer
            name: qsTr("Other server")
            line: qsTr("Last Media Server and servers that work like it")
            iconName: "server"
        }
    ]
    // The connected one; null for the service built into the app.
    readonly property Service connectedService:
        topic.connected ? topic.services.find(service => service.kind === App.source.service) ?? null : null

    title: qsTr("Accounts")

    component Service: QtObject {
        required property int kind
        required property string name
        required property string line
        required property string iconName
    }

    function lineFor(kind: int, line: string): string {
        if (topic.failure !== "" && App.source.service === kind)
            return topic.failure
        if (!topic.connected)
            return line
        return topic.connectedService ? qsTr("Disconnect first to switch") : qsTr("Sign out first to switch")
    }

    SettingsSection {
        shown: topic.connected

        SettingsAccountRow {
            readonly property string place: topic.connectedService
                ? App.source.serverAddress + " · " + App.source.accountName : qsTr("Magneto Account")

            title: topic.connectedService ? App.source.serviceName : App.source.accountName
            description: App.source.accountStatusError ? App.source.accountStatus
                : App.source.onlyThisPc ? place + " · " + App.source.accountStatus
                : place
            descriptionError: App.source.accountStatusError
            buttonText: App.source.signingOut ? qsTr("Signing out…")
                : topic.connectedService ? qsTr("Disconnect")
                : qsTr("Sign out")
            iconName: topic.connectedService ? topic.connectedService.iconName : ""
            buttonDanger: true
            busy: App.source.signingOut
            onButtonClicked: signOutDialog.open()

            ArtTile {
                anchors.fill: parent
                visible: !topic.connectedService
                radius: width / 2
                source: App.profile.avatarUrl
                artworkId: App.source.accountName
                standIn: Theme.listenerPicture
            }
        }
    }

    SettingsSection {
        Repeater {
            model: topic.services

            SettingsAccountRow {
                required property Service modelData

                shown: modelData !== topic.connectedService
                title: modelData.name
                description: topic.lineFor(modelData.kind, modelData.line)
                descriptionError: topic.failure !== "" && App.source.service === modelData.kind
                iconName: modelData.iconName
                buttonText: qsTr("Connect")
                available: !topic.connected
                onButtonClicked: connect.openFor(modelData)
            }
        }

        SettingsAccountRow {
            title: "Google Drive"
            description: qsTr("Songs you keep in your Drive")
            iconName: "folder"
            available: false
            note: qsTr("Coming later")
        }

        SettingsAccountRow {
            shown: App.source.signInOffered && (!topic.connected || topic.connectedService !== null)
            title: "Last Music"
            description: topic.lineFor(SourceModeViewModel.BuiltIn, qsTr("Invite only"))
            descriptionError: topic.failure !== "" && !App.source.customServer
            buttonText: qsTr("Sign in")
            available: !topic.connected
            onButtonClicked: App.source.requestSignIn()

            BrandMark {
                size: 40
            }
        }
    }

    SettingsSection {
        shown: App.settings.displayNameShown

        SettingsNameRow {}
    }

    Connections {
        target: App.source

        function onSignInRequested() {
            signIn.active = true
        }
    }

    Loader {
        id: signIn

        active: false
        sourceComponent: SignInDialog {
            Component.onCompleted: open()
            onClosed: signIn.active = false
        }
    }

    Loader {
        id: connect

        property Service chosen: null

        function openFor(service: Service) {
            chosen = service
            active = true
        }

        active: false
        sourceComponent: ConnectDialog {
            service: connect.chosen.kind
            serviceName: connect.chosen.name
            iconName: connect.chosen.iconName
            Component.onCompleted: open()
            onClosed: connect.active = false
        }
    }

    ConfirmDialog {
        id: signOutDialog

        title: topic.connectedService ? qsTr("Disconnect from %1?").arg(App.source.serviceName)
                                 : qsTr("Sign out of %1?").arg(AppInfo.displayName)
        description: topic.connectedService ? qsTr("Its music leaves this PC. Nothing is deleted on the server.")
                                            : qsTr("Your synced library will require signing in again on this device.")
        confirmLabel: topic.connectedService ? qsTr("Disconnect") : qsTr("Sign out")
        danger: true
        onConfirmed: App.source.signOut()
    }
}
