pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

Item {
    id: page

    required property bool canChoose
    required property bool dataSaver
    required property string quality
    required property string detail

    signal selected(bool dataSaver)
    signal back()

    implicitHeight: column.implicitHeight + 48

    Column {
        id: column

        y: 24
        width: Math.min(576, page.width - 32)
        anchors.horizontalCenter: parent.horizontalCenter

        SettingsButton {
            text: qsTr("←  Back")
            link: true
            onClicked: page.back()
        }

        AppText {
            text: qsTr("Audio Quality")
            font.family: SettingsStyle.family
            font.pixelSize: 30
            font.weight: Font.DemiBold
            color: Theme.fg
            bottomPadding: 22
            Accessible.role: Accessible.Heading
        }

        SettingsCard {
            width: column.width
            visible: page.canChoose

            QualityChoice {
                objectName: "bestAvailable"
                title: qsTr("Best available")
                description: qsTr("Allow lossless playback when the source supports it.")
                checked: !page.dataSaver
                onClicked: page.selected(false)
            }

            Rectangle {
                width: column.width
                height: 1
                color: SettingsStyle.line
            }

            QualityChoice {
                objectName: "dataSaver"
                title: qsTr("Data Saver")
                description: qsTr("Stream at lower quality on metered networks.")
                checked: page.dataSaver
                onClicked: page.selected(true)
            }
        }

        AppText {
            visible: !page.canChoose
            width: column.width
            text: qsTr("Streaming quality controls are unavailable for this source.")
            font: Theme.body
            wrapMode: Text.Wrap
            color: Theme.fgSecondary
        }

        Row {
            visible: page.quality !== ""
            topPadding: 24
            spacing: 12

            Image {
                anchors.verticalCenter: nowPlaying.verticalCenter
                source: "qrc:/qt/qml/LastMusicPlayer/player/Lossless.svg"
                sourceSize: Qt.size(62, 48)
                width: 31
                height: 24
                fillMode: Image.PreserveAspectFit
            }

            QualityText {
                id: nowPlaying

                width: column.width - 43
                title: qsTr("Now playing")
                description: page.quality + " · " + page.detail.split(" · ").join(" ")
            }
        }
    }

    component QualityChoice: T.RadioButton {
        id: choice

        required property string title
        required property string description

        width: parent ? parent.width : 0
        implicitHeight: implicitContentHeight + 30
        leftPadding: 51
        rightPadding: 18
        verticalPadding: 15
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        // The setting owns the selection, including changes from another device.
        checkable: false
        Accessible.name: title
        Accessible.description: description

        HoverHandler { cursorShape: Qt.PointingHandCursor }

        indicator: Rectangle {
            x: 19
            anchors.verticalCenter: parent.verticalCenter
            width: 18
            height: 18
            radius: 9
            color: "transparent"
            border.width: choice.checked ? 5 : 1
            border.color: choice.checked ? Theme.accentColor : Theme.fgSecondary
        }

        contentItem: QualityText {
            title: choice.title
            description: choice.description
        }

        background: Rectangle {
            radius: 12
            color: choice.hovered ? Theme.rowHover : "transparent"
            FocusRing { shown: choice.visualFocus; controlRadius: 12 }
        }
    }

    component QualityText: Column {
        id: copy

        required property string title
        required property string description

        spacing: 3
        AppText {
            text: copy.title
            font.family: SettingsStyle.family
            font.pixelSize: 15
            font.weight: Font.DemiBold
            color: Theme.fg
        }
        AppText {
            width: copy.width
            text: copy.description
            font.family: SettingsStyle.family
            font.pixelSize: 13
            wrapMode: Text.Wrap
            color: Theme.fgSecondary
        }
    }
}
