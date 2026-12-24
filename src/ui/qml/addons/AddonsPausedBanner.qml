import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// Why no addon does anything now, and what brings them back.
Rectangle {
    id: banner

    property string title: ""
    property string text: ""

    implicitHeight: row.implicitHeight + 2 * 14
    radius: 14
    color: Theme.accentSoft
    border.width: Theme.highContrast ? 1 : 0
    border.color: Theme.stroke

    RowLayout {
        id: row

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        spacing: 16

        Icon {
            name: "pause"
            size: 22
            color: Theme.accentColor
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            AppText {
                Layout.fillWidth: true
                text: banner.title
                font: Theme.trackTitle
                lineHeight: Theme.lineHeightTrackTitle
                lineHeightMode: Text.FixedHeight
                color: Theme.fg
                horizontalAlignment: Text.AlignLeft
                wrapMode: Text.Wrap
            }

            AppText {
                Layout.fillWidth: true
                text: banner.text
                font: Theme.settingsLanguageText
                lineHeight: Theme.lineHeightSettingsLanguageText
                lineHeightMode: Text.FixedHeight
                color: Theme.fgSecondary
                horizontalAlignment: Text.AlignLeft
                wrapMode: Text.Wrap
            }
        }
    }
}
