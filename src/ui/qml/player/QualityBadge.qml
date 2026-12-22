import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// Keep the last label during the fade out.
Item {
    id: badge

    signal settingsRequested()

    activeFocusOnTab: shown
    Keys.onReturnPressed: detailTip.toggle()
    Keys.onEnterPressed: detailTip.toggle()
    Keys.onSpacePressed: detailTip.toggle()
    FocusRing { shown: badge.activeFocus; controlRadius: 4 }

    // What to show; empty hides the mark.
    property string text: ""
    property string detail: ""
    readonly property bool shown: badge.text !== ""

    property string shownText: ""
    property string shownDetail: ""

    onTextChanged: {
        if (badge.text !== "") {
            badge.shownText = badge.text
            badge.shownDetail = badge.detail
        } else {
            detailTip.close()
        }
    }
    onDetailChanged: {
        if (badge.text !== "")
            badge.shownDetail = badge.detail
    }

    implicitWidth: label.implicitWidth
    implicitHeight: label.implicitHeight
    opacity: badge.shown ? 1 : 0
    visible: opacity > 0

    Accessible.role: Accessible.Button
    Accessible.name: badge.shownText
    Accessible.description: badge.shownDetail
    Accessible.onPressAction: detailTip.toggle()

    Behavior on opacity {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.chipFade }
    }

    Row {
        id: label

        spacing: 6

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: "wave"
            size: 16
            color: Theme.fgSecondary
        }

        AppText {
            anchors.verticalCenter: parent.verticalCenter
            text: badge.shownText
            font: Theme.qualityLabel
            lineHeight: Theme.lineHeightQualityLabel
            lineHeightMode: Text.FixedHeight
            color: Theme.fgSecondary
        }
    }

    HoverHandler {
        cursorShape: badge.shownDetail !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    TapHandler {
        enabled: badge.shown && badge.shownDetail !== ""
        onTapped: detailTip.toggle()
    }

    T.Popup {
        id: detailTip

        function toggle() {
            if (visible)
                close()
            else if (badge.shown && badge.shownDetail !== "")
                open()
        }

        x: (badge.width - width) / 2
        y: -height - 16
        width: 354
        height: 220
        padding: 0
        margins: 8
        focus: true
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent

        background: Rectangle {
            radius: 11
            color: Theme.dark ? Theme.surface : "#fafafa"
            border.color: Theme.dark ? Theme.strokeStrong : "#d7d7d7"
            BoxShadow {
                anchors.fill: parent
                z: -1
                radius: 11
                layers: Theme.shadowFlyout
            }
        }

        contentItem: Item {
            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 22
                width: 88
                height: 67
                sourceSize: Qt.size(176, 134)
                source: "qrc:/qt/qml/LastMusicPlayer/player/Lossless.svg"
            }
            AppText {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 90
                height: 25
                verticalAlignment: Text.AlignVCenter
                text: badge.shownText
                font.family: Theme.fontText
                font.pixelSize: 17
                font.weight: Font.Bold
                color: Theme.fg
            }
            AppText {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 115
                height: 25
                verticalAlignment: Text.AlignVCenter
                text: badge.shownDetail.split(" · ").join(" ")
                font.family: Theme.fontText
                font.pixelSize: 18
                color: Theme.fg
            }
            T.Button {
                id: settings

                objectName: "openQuality"

                x: 21
                y: 162
                width: parent.width - 42
                height: 37
                text: qsTr("Audio Quality Settings")
                focus: true
                focusPolicy: Qt.StrongFocus
                hoverEnabled: true
                onClicked: {
                    detailTip.close()
                    badge.settingsRequested()
                }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                contentItem: AppText {
                    text: settings.text
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    color: Theme.fg
                    font.family: Theme.fontText
                    font.pixelSize: 18
                }
                background: Rectangle {
                    radius: 6
                    color: settings.hovered ? SettingsStyle.controlHover
                        : Theme.dark ? SettingsStyle.control : "#a0ffffff"
                    border.color: SettingsStyle.controlBorder
                    FocusRing { shown: settings.visualFocus; controlRadius: 6 }
                }
            }
        }
    }
}
