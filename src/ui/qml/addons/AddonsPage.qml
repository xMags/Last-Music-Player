pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The addons that find and play music for the app: the built-in ones, then the
// playback addons in the order they are asked, and the card that adds one.
Item {
    id: page

    readonly property PlaybackAddonModel playbackAddons: App.addons.playbackAddons
    readonly property bool paused: App.addons.paused

    implicitHeight: content.implicitHeight + content.anchors.topMargin + 40

    Component.onCompleted: App.addons.openPage()
    Component.onDestruction: App.addons.closePage()

    ColumnLayout {
        id: content

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 32
        anchors.leftMargin: Theme.contentGutter
        anchors.rightMargin: Theme.contentGutter + Theme.contentScrollLane
        spacing: 0

        AppText {
            Layout.fillWidth: true
            Layout.bottomMargin: 20
            text: qsTr("Addons")
            font: Theme.viewTitle
            lineHeight: 40
            lineHeightMode: Text.FixedHeight
            color: Theme.fg
            horizontalAlignment: Text.AlignLeft
            elide: Text.ElideRight
            Accessible.role: Accessible.Heading
        }

        AddonsPausedBanner {
            Layout.fillWidth: true
            Layout.bottomMargin: 18
            visible: page.paused
            title: App.addons.pausedTitle
            text: App.addons.pausedText
        }

        MelometaCard {
            Layout.fillWidth: true
        }

        RadiometaCard {
            Layout.fillWidth: true
            Layout.topMargin: 16
        }

        AppText {
            Layout.fillWidth: true
            Layout.topMargin: 34
            Layout.bottomMargin: 16
            visible: cards.visible
            text: qsTr("Playback")
            font: Theme.sectionTitle
            lineHeight: Theme.lineHeightSectionTitle
            lineHeightMode: Text.FixedHeight
            color: Theme.fg
            horizontalAlignment: Text.AlignLeft
            Accessible.role: Accessible.Heading
        }

        ColumnLayout {
            id: cards

            readonly property int count: addonCards.count

            Layout.fillWidth: true
            visible: count > 0 || !page.paused
            spacing: 16

            Repeater {
                id: addonCards

                model: page.playbackAddons

                PlaybackAddonCard {
                    id: card

                    required property int index
                    required property string addonId
                    required property bool needsKey

                    Layout.fillWidth: true
                    paused: page.paused
                    onSwitchRequested: value => App.addons.setPlaybackAddonOn(addonId, value)
                    onRetryRequested: App.addons.retryPlaybackAddon(addonId)
                    onKeyChangeRequested: addDialog.openForKey(addonId)
                    onMenuRequested: (button, byKeyboard) => cardMenu.openFor(card, button, byKeyboard)
                }
            }

            AddAddonCard {
                Layout.fillWidth: true
                visible: !page.paused
                first: cards.count === 0
                onClicked: addDialog.open()
            }
        }
    }

    ActionMenu {
        id: cardMenu

        property string addonId: ""
        property string addonName: ""

        function openFor(card, button, byKeyboard) {
            addonId = card.addonId
            addonName = card.name
            menuItems.clear()
            if (cards.count > 1) {
                menuItems.addItem("up", qsTr("Move up"), "arrow-up", false, false, card.index > 0)
                menuItems.addItem("down", qsTr("Move down"), "arrow-down", false, false, card.index < cards.count - 1)
            }
            if (card.needsKey)
                menuItems.addItem("key", qsTr("Change key"), "key")
            menuItems.addItem("remove", qsTr("Remove"), "trash", true, true)

            const below = button.mapToItem(parent, Direction.place(button.width - width, 0, button.width), button.height + 4)
            openAt(below.x, below.y)
            keyboardActive = byKeyboard
        }

        items: MenuItemListModel {
            id: menuItems
        }
        onTriggered: itemId => {
            if (itemId === "up")
                App.addons.movePlaybackAddonUp(addonId)
            else if (itemId === "down")
                App.addons.movePlaybackAddonDown(addonId)
            else if (itemId === "key")
                addDialog.openForKey(addonId)
            else
                removeDialog.openFor(addonId, addonName)
        }
    }

    AddAddonDialog {
        id: addDialog
    }

    SettingsConfirmDialog {
        id: removeDialog

        property string addonId: ""
        property string addonName: ""

        function openFor(id, name) {
            addonId = id
            addonName = name
            open()
        }

        title: qsTr("Remove %1?").arg(addonName)
        description: qsTr("Songs stop playing through it, and its key is deleted from this PC. You can add it again.")
        confirmLabel: qsTr("Remove")
        onConfirmed: App.addons.removePlaybackAddon(addonId)
    }
}
