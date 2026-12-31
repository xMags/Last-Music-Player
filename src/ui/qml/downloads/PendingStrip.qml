pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// .offline-pending: one bar above the downloaded songs (how many, the
// song coming in now, how many are done, the speed and the batch's
// bar), opening to every song on its way with a cancel button each.
// A long queue never pushes the downloaded songs down.
Item {
    id: strip

    property bool open: false
    readonly property bool active: App.offline.pendingActive
    readonly property bool onlyFailed: !active && App.offline.pendingFailed > 0

    implicitHeight: box.height

    BoxShadow {
        anchors.fill: box
        radius: 12
        layers: Theme.shadow
    }

    Rectangle {
        id: box

        width: parent.width
        height: stripColumn.implicitHeight
        radius: 12
        color: Theme.surface
        border.width: 1
        border.color: Theme.stroke
        clip: true

        Column {
            id: stripColumn

            width: parent.width

            // .offline-pending-bar: 14px apart, padded 12px 16px.
            RowLayout {
                x: 16
                width: parent.width - 2 * 16
                height: Math.max(implicitHeight, 0) + 2 * 12
                spacing: 14

                Item {
                    implicitWidth: 26
                    implicitHeight: 26

                    DownloadRing {
                        anchors.centerIn: parent
                        visible: !strip.onlyFailed
                        size: 26
                        percent: App.offline.pendingPercent
                    }

                    Icon {
                        anchors.centerIn: parent
                        visible: strip.onlyFailed
                        name: "alert"
                        size: 22
                        color: Theme.danger
                    }
                }

                // .offline-pending-summary: the title 14px 600 with the
                // speed 10px after it; the line 12px tertiary; the bar
                // 6px below, at most 420px.
                Column {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: 2

                    Row {
                        width: parent.width
                        spacing: 10

                        AppText {
                            width: Math.min(implicitWidth, parent.width - (speed.visible ? speed.implicitWidth + 10 : 0))
                            text: Direction.parts(App.offline.pendingTitle)
                            font: Theme.stripTitle
                            color: Theme.fg
                            elide: Text.ElideRight
                        }

                        AppText {
                            id: speed

                            anchors.baseline: parent.children[0].baseline
                            visible: App.offline.pendingSpeed !== ""
                            text: App.offline.pendingSpeed
                            font: Theme.stripSpeed
                            color: Theme.accentColor
                        }
                    }

                    AppText {
                        width: parent.width
                        text: Direction.parts(App.offline.pendingDetail)
                        font: Theme.stripMeta
                        color: Theme.fgTertiary
                        elide: Text.ElideRight
                    }

                    Item {
                        width: 1
                        height: 4
                        visible: strip.active
                    }

                    ProgressLine {
                        anchors.left: parent.left
                        visible: strip.active
                        width: Math.min(420, parent.width)
                        percent: App.offline.pendingPercent
                        // A paused batch's bar is greyed.
                        fillColor: App.offline.paused ? Theme.fgSecondary : Theme.accentColor
                    }
                }

                StripPill {
                    visible: App.offline.pendingFailed > 0
                    text: App.offline.pendingFailed > 1 ? qsTr("Retry all") : qsTr("Retry")
                    onClicked: App.offline.retryAll()
                }

                StripPill {
                    visible: strip.active && App.offline.paused
                    text: qsTr("Resume")
                    iconName: "play"
                    Accessible.name: qsTr("Resume downloads")
                    onClicked: App.offline.resumeAll()
                }

                StripRound {
                    visible: strip.active && !App.offline.paused
                    iconName: "pause"
                    iconSize: 12
                    toolTipText: qsTr("Pause downloads")
                    onClicked: App.offline.pauseAll()
                }

                // .offline-pending-toggle: 12.5px 600 accent, a chevron
                // turned down (or up when open) 4px after.
                LinkButton {
                    id: toggle

                    text: strip.open ? qsTr("Hide") : qsTr("Show all")
                    labelFont: Theme.stripToggle
                    Accessible.name: text
                    implicitWidth: toggleRow.implicitWidth
                    contentItem: Row {
                        id: toggleRow

                        spacing: 4

                        AppText {
                            anchors.verticalCenter: parent.verticalCenter
                            text: toggle.text
                            font: Theme.stripToggle
                            color: Theme.accentColor
                        }

                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: "chevron"
                            size: 12
                            color: Theme.accentColor
                            rotation: strip.open ? 270 : 90
                        }
                    }
                    onClicked: strip.open = !strip.open
                }

                StripRound {
                    iconName: "close"
                    iconSize: 14
                    toolTipText: strip.active ? qsTr("Cancel all downloads") : qsTr("Remove failed downloads")
                    onClicked: App.offline.cancelAll()
                }
            }

            // .offline-pending-list: a hairline above, padded 6px 0, at
            // most 420px before it scrolls.
            Rectangle {
                visible: strip.open
                width: parent.width
                height: 1
                color: Theme.stroke
            }

            ListView {
                id: list

                acceptedButtons: Qt.NoButton
                visible: strip.open
                width: parent.width
                height: visible ? Math.min(420, contentHeight + 2 * 6) : 0
                topMargin: 6
                bottomMargin: 6
                clip: true
                interactive: contentHeight + 12 > height
                boundsBehavior: Flickable.StopAtBounds
                model: App.offline.pending

                AppScrollBar.vertical: AppScrollBar {}

                delegate: PendingRow {
                    width: list.width
                }
            }
        }
    }
}
