import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// One addon: its mark, name and what it does, or why it is paused, and its
// switch, with Move up and Remove for one the user added. Paused, the card is
// greyed out; it can still be moved and removed.
Rectangle {
    id: card

    property string title: ""
    property string description: ""
    property string iconName: ""
    // Why the addon does nothing now; empty while it can be used.
    property string pausedText: ""
    property bool checked: false
    property bool removable: false
    property bool canMoveUp: false
    readonly property bool paused: pausedText !== ""

    signal changeRequested(bool value)
    signal moveUpRequested()
    signal removeRequested()

    implicitHeight: row.implicitHeight + 2 * 18
    radius: 12
    color: SettingsStyle.card
    border.width: 1
    border.color: SettingsStyle.quiet

    RowLayout {
        id: row

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 20
        anchors.verticalCenter: parent.verticalCenter
        spacing: 16

        Rectangle {
            Layout.preferredWidth: 48
            Layout.preferredHeight: 48
            radius: 12
            color: card.paused ? SettingsStyle.off : Theme.accentColor

            Icon {
                anchors.centerIn: parent
                name: card.iconName
                size: 24
                color: card.paused ? SettingsStyle.card : Theme.accentInk
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3

            AppText {
                Layout.fillWidth: true
                text: card.title
                font.family: SettingsStyle.family
                font.pixelSize: 15
                font.weight: Font.DemiBold
                color: card.paused ? SettingsStyle.description : SettingsStyle.title
                elide: Text.ElideRight
            }

            AppText {
                Layout.fillWidth: true
                text: card.paused ? card.pausedText : card.description
                font.family: SettingsStyle.family
                font.pixelSize: 12
                color: SettingsStyle.description
                wrapMode: Text.Wrap
            }
        }

        RowLayout {
            visible: card.removable
            spacing: 4

            IconButton {
                visible: card.canMoveUp
                iconName: "arrow-up"
                Accessible.name: qsTr("Move %1 up").arg(card.title)
                onClicked: card.moveUpRequested()
            }

            IconButton {
                iconName: "trash"
                Accessible.name: qsTr("Remove %1").arg(card.title)
                onClicked: card.removeRequested()
            }
        }

        SettingsSwitch {
            checkable: false
            enabled: !card.paused
            checked: card.checked
            Accessible.name: card.title
            Accessible.description: card.paused ? card.pausedText : card.description
            onClicked: card.changeRequested(!card.checked)
        }
    }
}
