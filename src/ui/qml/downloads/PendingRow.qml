import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LastMusicPlayer

// .offline-pending-row: 36px cover, the title and artist, the status
// (120 to 200px), Retry when failed, and cancel; 14px apart, padded
// 7px 16px.
Item {
    id: row

    required property var modelData
    readonly property bool failed: modelData.state === "failed"

    implicitHeight: 36 + 2 * 7

    RowLayout {
        x: 16
        width: parent.width - 2 * 16
        anchors.verticalCenter: parent.verticalCenter
        spacing: 14

        ArtTile {
            Layout.preferredWidth: 36
            Layout.preferredHeight: 36
            radius: 6
            source: row.modelData.artworkUrl
            artworkId: "pending:" + row.modelData.itemId
        }

        Column {
            Layout.fillWidth: true
            Layout.minimumWidth: 0

            AppText {
                width: parent.width
                text: row.modelData.title
                font: Theme.stripTitle
                color: Theme.fg
                elide: Text.ElideRight
            }

            AppText {
                width: parent.width
                text: row.modelData.artist
                font: Theme.stripMeta
                color: Theme.fgTertiary
                elide: Text.ElideRight
            }
        }

        // .offline-pending-status: a bar and the percent (or what has
        // arrived), else "Starting...", "Paused", "Queued" or "Failed".
        RowLayout {
            Layout.minimumWidth: 120
            Layout.maximumWidth: 200
            Layout.preferredWidth: 200
            spacing: 10

            ProgressLine {
                Layout.fillWidth: true
                visible: row.modelData.state === "progress" || row.modelData.state === "receiving"
                percent: row.modelData.percent
                indeterminate: row.modelData.state === "receiving"
                Accessible.name: qsTr("Downloading %1").arg(row.modelData.title)
            }

            AppText {
                visible: row.modelData.state === "progress" || row.modelData.state === "receiving"
                Layout.minimumWidth: 32
                horizontalAlignment: Text.AlignRight
                text: row.modelData.state === "progress" ? row.modelData.percent + "%" : row.modelData.received
                font: Theme.stripMetaNumbers
                color: Theme.accentColor
            }

            AppText {
                Layout.fillWidth: true
                visible: row.modelData.state !== "progress" && row.modelData.state !== "receiving"
                text: row.failed ? qsTr("Failed")
                    : row.modelData.state === "starting" ? qsTr("Starting\u2026")
                    : row.modelData.state === "paused" ? qsTr("Paused") : qsTr("Queued")
                font: Theme.stripMeta
                color: row.failed ? Theme.danger : Theme.fgTertiary
                elide: Text.ElideRight

                HoverHandler {
                    id: errorHover

                    enabled: row.failed && row.modelData.error !== ""
                    cursorShape: Qt.WhatsThisCursor
                }

                ToolTip.visible: errorHover.hovered
                ToolTip.text: row.modelData.error
                ToolTip.delay: 500
            }
        }

        StripPill {
            visible: row.failed
            text: qsTr("Retry")
            onClicked: App.offline.retry(row.modelData.jobId, row.modelData.itemId)
        }

        StripRound {
            iconName: "close"
            iconSize: 14
            toolTipText: row.failed ? qsTr("Remove") : qsTr("Cancel download")
            Accessible.name: (row.failed ? qsTr("Remove %1") : qsTr("Cancel download %1")).arg(row.modelData.title)
            onClicked: App.offline.cancel(row.modelData.jobId, row.modelData.itemId)
        }
    }
}
