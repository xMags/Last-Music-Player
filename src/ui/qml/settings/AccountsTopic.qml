pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The account in use, the ones to sign in to instead, and those still to come. One at a time:
// the others wait until it is signed out.
SettingsGroup {
    id: topic

    readonly property bool connected: App.source.signedIn
    readonly property bool atOwnServer: App.source.customServer
    // Why the last sign-in failed, for the row it was tried from.
    readonly property string failure: !connected && App.source.accountStatusError ? App.source.accountStatus : ""

    title: qsTr("Accounts")

    function lineFor(ownServer: bool, line: string): string {
        if (topic.failure !== "" && topic.atOwnServer === ownServer)
            return topic.failure
        if (topic.connected)
            return qsTr("Sign out first to switch")
        return App.source.signInOffered ? line : App.source.accountStatus
    }

    SettingsSection {
        shown: topic.connected

        SettingsAccountRow {
            readonly property string place: topic.atOwnServer ? App.source.serverAddress : qsTr("Magneto Account")

            title: App.source.accountName
            description: App.source.accountStatusError ? App.source.accountStatus
                : App.source.onlyThisPc ? place + " · " + App.source.accountStatus
                : place
            descriptionError: App.source.accountStatusError
            buttonText: App.source.signingOut ? qsTr("Signing out…")
                : topic.atOwnServer ? qsTr("Disconnect")
                : qsTr("Sign out")
            buttonDanger: true
            busy: App.source.signingOut
            onButtonClicked: signOutDialog.open()

            ArtTile {
                anchors.fill: parent
                radius: width / 2
                source: App.profile.avatarUrl
                artworkId: App.source.accountName
                standIn: Theme.listenerPicture
            }
        }
    }

    SettingsSection {
        SettingsAccountRow {
            shown: !topic.connected || topic.atOwnServer
            title: "Last Music"
            description: topic.lineFor(false, qsTr("Your library, playlists and likes on all your devices"))
            descriptionError: topic.failure !== "" && !topic.atOwnServer
            buttonText: qsTr("Sign in")
            buttonPrimary: true
            available: App.source.signInOffered && !topic.connected
            onButtonClicked: App.source.requestSignIn()

            BrandMark {
                size: 40
            }
        }

        SettingsAccountRow {
            shown: !topic.connected || !topic.atOwnServer
            title: qsTr("Your own server")
            description: topic.lineFor(true, qsTr("Your library, from a media server you run"))
            descriptionError: topic.failure !== "" && topic.atOwnServer
            iconName: "solid-dns"
            buttonText: qsTr("Connect")
            available: App.source.signInOffered && !topic.connected
            onButtonClicked: App.source.requestSignIn(true)
        }

        Repeater {
            model: [
                { name: "Jellyfin", line: qsTr("Music from your Jellyfin server"), iconName: "monitor-play" },
                { name: "Subsonic", line: qsTr("Navidrome and other Subsonic servers"), iconName: "waveform" },
                { name: "Google Drive", line: qsTr("Songs you keep in your Drive"), iconName: "folder" },
                { name: "Telegram", line: qsTr("Songs from your chats and channels"), iconName: "solid-chat" }
            ]

            SettingsAccountRow {
                required property var modelData

                title: modelData.name
                description: modelData.line
                iconName: modelData.iconName
                available: false
                note: qsTr("Coming later")
            }
        }
    }

    SettingsSection {
        shown: App.settings.displayNameShown

        SettingsNameRow {}
    }

    Connections {
        target: App.source

        function onSignInRequested(atOwnServer) {
            signIn.startsAtServer = atOwnServer
            signIn.active = true
        }
    }

    Loader {
        id: signIn

        property bool startsAtServer: false

        active: false
        sourceComponent: SignInDialog {
            startsAtServer: signIn.startsAtServer
            Component.onCompleted: open()
            onClosed: signIn.active = false
        }
    }

    ConfirmDialog {
        id: signOutDialog

        title: topic.atOwnServer ? qsTr("Disconnect from %1?").arg(App.source.serverAddress)
                                 : qsTr("Sign out of %1?").arg(AppInfo.displayName)
        description: qsTr("Your synced library will require signing in again on this device.")
        confirmLabel: topic.atOwnServer ? qsTr("Disconnect") : qsTr("Sign out")
        danger: true
        onConfirmed: App.source.signOut()
    }
}
