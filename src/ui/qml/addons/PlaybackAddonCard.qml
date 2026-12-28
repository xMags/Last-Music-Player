pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import LastMusicPlayer

// A playback addon in the colour of its own logo, beside things that play music: its
// address and how it is, what it does, and a menu for the rest. The menu also works
// while the card is paused.
AddonCard {
    id: card

    required property string address
    required property int status
    required property url logoSource
    required property list<string> pictures

    readonly property bool wrongKey: status === PlaybackAddonModel.WrongKey

    signal retryRequested()
    signal keyChangeRequested()
    signal menuRequested(Item button, bool byKeyboard)

    origin: address
    statusText: {
        switch (card.status) {
        case PlaybackAddonModel.Off:
            return qsTr("Off")
        case PlaybackAddonModel.Checking:
            return qsTr("Checking…")
        case PlaybackAddonModel.Ready:
            return qsTr("Ready")
        case PlaybackAddonModel.Unreachable:
            return qsTr("Can't be reached")
        case PlaybackAddonModel.WrongKey:
            return qsTr("Wrong key")
        }
        return ""
    }
    actionText: wrongKey ? qsTr("Change key")
        : status === PlaybackAddonModel.Unreachable ? qsTr("Try again") : ""
    switchedOn: status !== PlaybackAddonModel.Off
    roomyWidth: 648
    wordsWidth: 390
    pictureReach: AddonsStyle.shelfReach
    logo: AddonLogo {
        implicitWidth: 64
        implicitHeight: 64
        source: card.logoSource
        addonName: card.name
        layer.enabled: card.quiet
        layer.effect: MultiEffect {
            saturation: -1
        }
    }
    picture: AddonShelf {
        objects: card.pictures
        room: card.room
    }
    onActionRequested: wrongKey ? keyChangeRequested() : retryRequested()

    IconButton {
        id: more

        objectName: "addonMenuButton"
        iconName: "more"
        iconSize: 20
        shape: IconButton.Overlay
        Accessible.name: qsTr("More for %1").arg(card.name)
        onClicked: card.menuRequested(more, more.visualFocus)
    }
}
