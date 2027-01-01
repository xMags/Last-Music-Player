import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// What the quality badge opens: the lossless mark, the playing song's quality and format
// ("24-bit · 96 kHz · FLAC"), what that means, and the way to its settings.
DialogFrame {
    id: dialog

    required property string quality
    required property string format
    required property string meaning

    // Open and not on its way out: `visible` lasts until it has faded away.
    property bool showing: false

    signal settingsRequested()

    onAboutToShow: showing = true
    onAboutToHide: showing = false
    onOpened: okButton.forceActiveFocus(Qt.PopupFocusReason)

    contentItem: Item {
        implicitHeight: layout.implicitHeight
        transform: Translate { y: dialog.rise }
        Accessible.role: Accessible.Dialog
        Accessible.name: dialog.quality

        ColumnLayout {
            id: layout

            anchors.fill: parent
            spacing: 0

            // The mark is shorter than its square icon: the row keeps the mark's height.
            Item {
                Layout.fillWidth: true
                Layout.topMargin: 10
                implicitHeight: 62

                Icon {
                    anchors.centerIn: parent
                    name: "lossless"
                    size: 96
                    color: Theme.fg
                }
            }

            AppText {
                Layout.fillWidth: true
                Layout.topMargin: 16
                text: dialog.quality
                font: Theme.modalTitle
                lineHeight: Theme.lineHeightModalTitle
                lineHeightMode: Text.FixedHeight
                horizontalAlignment: Text.AlignHCenter
                color: Theme.fg
                Accessible.role: Accessible.Heading
            }

            AppText {
                Layout.fillWidth: true
                Layout.topMargin: 2
                text: dialog.format
                font: Theme.trackTitle
                lineHeight: Theme.lineHeightTrackTitle
                lineHeightMode: Text.FixedHeight
                horizontalAlignment: Text.AlignHCenter
                color: Theme.fg
            }

            AppText {
                Layout.fillWidth: true
                // Narrow enough for two lines of about the same length.
                Layout.maximumWidth: 240
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 10
                text: dialog.meaning
                font: Theme.modalDescription
                lineHeight: Theme.lineHeightModalDescription
                lineHeightMode: Text.FixedHeight
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                color: Theme.fgSecondary
            }

            RowLayout {
                Layout.topMargin: 24
                Layout.alignment: Qt.AlignRight
                spacing: 8

                DialogButton {
                    objectName: "openAudioQuality"
                    text: qsTr("Quality settings")
                    onClicked: {
                        dialog.close()
                        dialog.settingsRequested()
                    }
                }

                DialogButton {
                    id: okButton

                    kind: DialogButton.Primary
                    text: qsTr("OK")
                    onClicked: dialog.close()
                }
            }
        }
    }
}
