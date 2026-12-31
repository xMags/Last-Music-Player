import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The top of the welcome flow: the app's name, the two steps, and the account with Sign out,
// or Close when the flow was opened later.
Item {
    id: head

    implicitHeight: 44

    Row {
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        spacing: 10

        BrandMark {
            anchors.verticalCenter: parent.verticalCenter
            size: 28
        }

        AppText {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Last Music")
            font: Theme.welcomeBrand
            color: Theme.fg
        }
    }

    Row {
        anchors.centerIn: parent
        spacing: 10

        Step {
            text: qsTr("Languages")
            reached: true
            current: App.welcome.step === "languages"
        }

        Step {
            text: qsTr("Artists")
            reached: current
            current: App.welcome.step === "artists"
        }
    }

    AppButton {
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        visible: App.welcome.closable
        variant: AppButton.Subtle
        iconName: "close"
        iconSize: 16
        text: qsTr("Close")
        onClicked: App.welcome.close()
    }

    T.AbstractButton {
        id: account

        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        visible: !App.welcome.closable
        implicitWidth: 44
        implicitHeight: 44
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.name: qsTr("Account: %1").arg(App.profile.name)
        onClicked: accountMenu.showing ? accountMenu.close() : accountMenu.open()

        HoverHandler { cursorShape: Qt.PointingHandCursor }

        contentItem: Item {
            AccountFace {
                anchors.centerIn: parent
                width: 36
            }
        }

        background: ButtonSurface {
            radius: height / 2
            color: account.hovered ? Theme.hover : Qt.alpha(Theme.hover, 0)
            focusShown: account.visualFocus
        }
    }

    T.Popup {
        id: accountMenu

        property bool showing: false

        parent: account
        x: Direction.place(account.width - width, width, account.width)
        y: account.height + 8
        padding: 8
        width: 240
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
        onAboutToShow: showing = true
        onAboutToHide: showing = false

        exit: PopupExit {}
        background: MenuSurface {}

        contentItem: Column {
            spacing: 6

            Row {
                anchors.left: parent.left
                spacing: 12
                padding: 6

                AccountFace {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 44
                }

                Column {
                    anchors.verticalCenter: parent.verticalCenter

                    AppText {
                        width: 150
                        text: App.profile.name
                        font: Theme.welcomeAccountName
                        color: Theme.fg
                        elide: Text.ElideRight
                    }

                    AppText {
                        anchors.left: parent.left
                        text: qsTr("Signed in")
                        font: Theme.connectDetail
                        color: Theme.fgSecondary
                    }
                }
            }

            AppButton {
                width: parent.width
                variant: AppButton.Subtle
                iconName: "logout"
                iconSize: 16
                text: qsTr("Sign out")
                onClicked: {
                    accountMenu.close()
                    App.source.signOut()
                }
            }
        }
    }

    // One step: a bar over its name, in the accent once reached.
    component Step: Column {
        id: step

        property alias text: label.text
        property bool reached: false
        property bool current: false

        width: 104
        spacing: 8

        Rectangle {
            width: parent.width
            height: 3
            radius: 1.5
            color: step.reached ? Theme.accentColor : Theme.strokeStrong

            ColorFade on color {}
        }

        AppText {
            id: label

            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            font: Theme.welcomeStepLabel
            color: step.current ? Theme.fg : Theme.fgSecondary
            elide: Text.ElideRight
        }
    }

    component AccountFace: ArtTile {
        height: width
        radius: width / 2
        source: App.profile.avatarUrl
        artworkId: "account"
        standIn: Theme.listenerPicture
    }
}
