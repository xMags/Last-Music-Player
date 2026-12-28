import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// One place the music comes from: its icon with a button across from it, the
// name, a line about it, and how it is doing beside a dot that is green while
// it brings music. A paused one is quieter; one that is `alone` is framed in the
// accent colour.
Item {
    id: card

    property string title: ""
    property string description: ""
    property string iconName: ""
    property string status: ""
    property bool working: false
    // `status` is what went wrong.
    property bool failed: false
    property bool paused: false
    property bool alone: false
    property string buttonText: ""
    // What the button is for, where its text alone doesn't say.
    property string buttonName: buttonText
    property bool buttonBusy: false

    signal buttonClicked()

    readonly property color ink: paused ? SettingsStyle.description : SettingsStyle.title

    implicitHeight: Math.max(166, body.implicitHeight + 2 * 18)
    Accessible.role: Accessible.Grouping
    Accessible.name: title
    Accessible.description: status

    // The other cards' shadow (SettingsCard).
    BoxShadow {
        anchors.fill: parent
        visible: !Theme.dark && !card.paused
        radius: face.radius
        layers: Theme.shadowCard
    }

    Rectangle {
        id: face

        anchors.fill: parent
        radius: 12
        color: card.alone ? SettingsStyle.chosenFill
            : card.paused ? Qt.alpha(SettingsStyle.card, 0.45)
            : SettingsStyle.card
        border.width: 1
        border.color: card.alone ? Theme.accentColor : Theme.dark ? SettingsStyle.quiet : Theme.stroke

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.settingsFade; easing: Motion.ease }
        }

        Behavior on border.color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.settingsFade; easing: Motion.ease }
        }
    }

    ColumnLayout {
        id: body

        anchors.fill: parent
        anchors.margins: 18
        spacing: 0

        RowLayout {
            Layout.fillWidth: true

            Icon {
                name: card.iconName
                size: 22
                color: card.ink
            }

            Item {
                Layout.fillWidth: true
            }

            SettingsButton {
                implicitHeight: 32
                visible: card.buttonText !== ""
                text: card.buttonText
                working: card.buttonBusy
                enabled: !card.buttonBusy
                Accessible.name: card.buttonName
                onClicked: card.buttonClicked()
            }
        }

        AppText {
            Layout.fillWidth: true
            Layout.topMargin: 10
            text: card.title
            font.family: SettingsStyle.family
            font.pixelSize: 15
            font.weight: Font.DemiBold
            color: card.ink
            horizontalAlignment: Text.AlignLeft
            elide: Text.ElideRight
        }

        AppText {
            Layout.fillWidth: true
            Layout.topMargin: 2
            text: card.description
            font.family: SettingsStyle.family
            font.pixelSize: 12
            lineHeight: 18
            lineHeightMode: Text.FixedHeight
            color: SettingsStyle.description
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.Wrap
        }

        Item {
            Layout.fillHeight: true
            Layout.minimumHeight: 12
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: 5
                Layout.preferredWidth: 8
                Layout.preferredHeight: 8
                radius: 4
                color: card.failed ? Theme.danger : card.working ? Theme.sourceReady : SettingsStyle.off
            }

            AppText {
                Layout.fillWidth: true
                text: Direction.parts(card.status)
                font.family: SettingsStyle.family
                font.pixelSize: 12
                lineHeight: 18
                lineHeightMode: Text.FixedHeight
                color: card.failed ? Theme.danger : SettingsStyle.description
                horizontalAlignment: Text.AlignLeft
                wrapMode: Text.Wrap
            }
        }
    }
}
