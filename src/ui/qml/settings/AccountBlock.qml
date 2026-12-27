pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The account: a card labelled Account with one row, the 48px avatar (the
// picture, or a listener while there is none), the name in semibold
// and "Signed in as @username" with the plan under it, and Sign out (asked
// first), a sign-out error under the row. Signed out, the same row says why
// and offers Sign in, or Cancel while the browser is open.
SettingsSection {
    id: card

    signal signInRequested()

    readonly property bool signedIn: App.source.signedIn

    title: qsTr("Account")

    SettingsBlock {
        keywords: qsTr("Account") + "\n" + qsTr("Sign out") + "\n" + qsTr("Sign in") + "\n" + App.profile.name

        RowLayout {
            width: parent.width
            height: Math.max(44, implicitHeight)
            spacing: 16

            ArtTile {
                Layout.preferredWidth: 48
                Layout.preferredHeight: 48
                radius: 24
                source: card.signedIn ? App.profile.avatarUrl : ""
                artworkId: App.profile.name
                standIn: Theme.listenerPicture
            }

            SettingsRowText {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                title: card.signedIn ? App.profile.name : qsTr("Not signed in")
                titleStrong: true
                description: {
                    if (!card.signedIn)
                        return App.source.accountStatus
                    // On a server chosen by address: where the account lives.
                    if (App.source.customServer)
                        return [App.source.serverName, App.source.serverAddress].join(" · ")
                    const parts = [App.source.accountUsername !== "" ? qsTr("Signed in as %1").arg(App.source.accountUsername)
                                                                     : qsTr("Signed in")]
                    if (App.profile.plan !== "")
                        parts.push(App.profile.plan)
                    return parts.join(" · ")
                }
                descriptionError: !card.signedIn && App.source.accountStatusError
            }

            SettingsButton {
                visible: card.signedIn
                enabled: !App.source.signingOut
                working: App.source.signingOut
                text: App.source.signingOut ? qsTr("Signing out…") : qsTr("Sign out")
                onClicked: signOutDialog.open()
            }

            SettingsButton {
                visible: !card.signedIn && !App.source.signingIn
                primary: true
                text: qsTr("Sign in")
                onClicked: card.signInRequested()
            }

            SettingsButton {
                visible: App.source.signingIn
                text: qsTr("Cancel")
                onClicked: App.source.cancelSignIn()
            }
        }
    }

    SettingsBlock {
        shown: card.signedIn && App.source.signOutError !== ""
        joined: true

        AppText {
            width: parent.width
            text: App.source.signOutError
            font.family: SettingsStyle.family
            font.pixelSize: 12
            color: Theme.danger
            wrapMode: Text.Wrap
        }
    }

    SettingsConfirmDialog {
        id: signOutDialog

        title: qsTr("Sign out of %1?").arg(AppInfo.displayName)
        description: qsTr("Your synced library will require signing in again on this device.")
        confirmLabel: qsTr("Sign out")
        onConfirmed: App.source.signOut()
    }
}
