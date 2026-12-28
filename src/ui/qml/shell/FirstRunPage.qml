import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The page of the first start (App.firstRun), before the shell: the sign-in
// screen, which can be continued from without an account. A build without an
// account service says hello instead.
Item {
    Component.onCompleted: {
        if (App.source.signInOffered)
            signIn.open()
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.bg
    }

    TitleStrip {
        id: strip

        width: parent.width
        visible: App.windowChrome.custom
        z: 2
    }

    Flickable {
        id: pageScroll

        anchors.fill: parent
        anchors.topMargin: strip.visible ? strip.height : 0
        visible: !App.source.signInOffered
        contentWidth: width
        contentHeight: Math.max(height, column.implicitHeight + 2 * 48)
        boundsBehavior: Flickable.StopAtBounds

        AppScrollBar.vertical: AppScrollBar {}

        WheelScroll { flickable: pageScroll }

        ColumnLayout {
            id: column

            width: Math.min(parent.width - 2 * 32, 620)
            anchors.horizontalCenter: parent.horizontalCenter
            y: Math.max(48, (parent.height - implicitHeight) / 2)
            spacing: 24

            BrandMark {
                Layout.alignment: Qt.AlignHCenter
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8

                AppText {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("Welcome to %1").arg(AppInfo.displayName)
                    font: Theme.settingsHeading
                    lineHeight: Theme.lineHeightSettingsHeading
                    lineHeightMode: Text.FixedHeight
                    color: Theme.fg
                    wrapMode: Text.Wrap
                }

                AppText {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("Find music from around the world, listen to live radio, and play the songs on your PC.")
                    font: Theme.body
                    color: Theme.fgSecondary
                    wrapMode: Text.Wrap
                }
            }

            AppButton {
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("Continue")
                variant: AppButton.Accent
                onClicked: App.firstRun.finish()
            }
        }
    }

    SignInDialog {
        id: signIn

        firstStart: true
        onContinued: App.firstRun.finish()
    }
}
