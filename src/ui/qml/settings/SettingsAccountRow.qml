import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// One account or service on the Accounts page: its picture (the row's child, or `iconName`
// on a tile), its words and a button. One that is not `available` is faded; `note` stands
// in the place of its button.
Item {
    id: row

    property string title: ""
    property string description: ""
    property bool descriptionError: false
    property string iconName: ""
    property string buttonText: ""
    property bool buttonPrimary: false
    property bool buttonDanger: false
    property bool busy: false
    property bool available: true
    property string note: ""
    property bool shown: true
    default property alias picture: pictureSlot.data

    signal buttonClicked()

    width: parent ? parent.width : 0
    visible: shown && search.matches
    implicitHeight: Math.max(SettingsStyle.rowHeight, layout.implicitHeight + 2 * SettingsStyle.rowPadding)

    SettingsRowFace { row: row }

    SettingsSearchable {
        id: search

        row: row
        searchText: [row.title, row.description, row.buttonText].join("\n")
    }

    RowLayout {
        id: layout

        anchors.fill: parent
        anchors.leftMargin: SettingsStyle.rowInset
        anchors.rightMargin: SettingsStyle.rowInset
        spacing: 16
        opacity: row.available ? 1 : Theme.disabledOpacity

        Item {
            id: pictureSlot

            Layout.preferredWidth: 40
            Layout.preferredHeight: 40

            Rectangle {
                anchors.fill: parent
                visible: row.iconName !== ""
                radius: 8
                color: Theme.neutral

                Icon {
                    anchors.centerIn: parent
                    name: row.iconName !== "" ? row.iconName : "person"
                    size: SettingsStyle.iconSize
                    color: SettingsStyle.title
                }
            }
        }

        SettingsRowText {
            Layout.fillWidth: true
            title: row.title
            description: row.description
            descriptionError: row.descriptionError
        }

        AppText {
            visible: row.note !== ""
            text: row.note
            font.family: SettingsStyle.family
            font.pixelSize: 13
            color: SettingsStyle.description
        }

        SettingsButton {
            visible: row.buttonText !== "" && row.note === ""
            text: row.buttonText
            primary: row.buttonPrimary && row.available
            danger: row.buttonDanger
            working: row.busy
            enabled: row.available && !row.busy
            // The whole row is faded already.
            opacity: row.busy ? Theme.disabledOpacity : 1
            Accessible.description: row.title
            onClicked: row.buttonClicked()
        }
    }
}
