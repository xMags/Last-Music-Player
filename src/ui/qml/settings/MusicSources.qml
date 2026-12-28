import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// Where the music comes from, side by side: the addons, the account and the
// user's own files. Nothing is picked here; each card says how its source is
// doing and leads to it.
GridLayout {
    id: root

    signal filesRequested()

    readonly property string searchText: [
        qsTr("Your music"), qsTr("Music source"), addons.title, addons.description, account.title, account.description,
        qsTr("Sign in"), qsTr("Sign out"), App.profile.name, files.title, files.description
    ].join("\n")

    visible: SettingsStyle.matches(root.searchText)
    columns: width < 600 ? 1 : 3
    columnSpacing: 12
    rowSpacing: 12

    MusicSourceCard {
        id: addons

        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 1
        title: qsTr("Addons")
        description: qsTr("Find music, listen to live radio and play more with the addons you add.")
        iconName: "nav-addons"
        status: App.addons.summary
        working: App.addons.anyOn
        paused: App.addons.paused
        buttonText: qsTr("Manage")
        buttonName: qsTr("Manage addons")
        onButtonClicked: App.navigator.openView(Route.Addons)
    }

    MusicSourceCard {
        id: account

        readonly property bool signedIn: App.source.signedIn

        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 1
        title: qsTr("Account")
        // On a server chosen by address: where the account lives.
        description: signedIn && App.source.customServer
            ? qsTr("Your library, playlists and likes, from your server at %1.").arg(App.source.serverAddress)
            : qsTr("Your library, playlists and likes, the same on all your devices.")
        iconName: "person"
        status: App.source.accountStatus
        working: App.source.accountShown && signedIn
        failed: App.source.accountStatusError
        paused: App.source.onlyThisPc
        buttonText: !App.source.signInOffered ? ""
            : !signedIn ? qsTr("Sign in")
            : App.source.signingOut ? qsTr("Signing out…")
            : qsTr("Sign out")
        buttonBusy: App.source.signingOut
        onButtonClicked: {
            if (signedIn)
                signOutDialog.open()
            else
                App.source.requestSignIn()
        }
    }

    MusicSourceCard {
        id: files

        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 1
        title: qsTr("Your files")
        description: qsTr("Your music folder and downloads on this PC. They always play.")
        iconName: "folder"
        status: App.source.filesStatus
        working: App.source.songsOnThisPc > 0
        alone: App.source.onlyThisPc
        buttonText: qsTr("Manage")
        buttonName: qsTr("Manage your files")
        onButtonClicked: root.filesRequested()
    }

    SettingsConfirmDialog {
        id: signOutDialog

        title: qsTr("Sign out of %1?").arg(AppInfo.displayName)
        description: qsTr("Your synced library will require signing in again on this device.")
        confirmLabel: qsTr("Sign out")
        onConfirmed: App.source.signOut()
    }
}
