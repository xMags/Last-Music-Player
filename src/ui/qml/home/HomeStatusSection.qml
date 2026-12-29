pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// Home's catalogue status: placeholder shelves while the catalogue loads, a
// notice with "Try again" when it could not, or a quiet line when the charts
// shown are cached.
Column {
    id: status

    // Between this and the next section, and between the placeholder shelves.
    required property real gap

    // One of the three below shows at a time.
    bottomPadding: gap

    // Nothing to show yet: three shelves of placeholders, as far apart as
    // Home's sections.
    Column {
        width: parent.width
        visible: App.home.catalogSkeleton
        spacing: status.gap

        Repeater {
            model: App.home.catalogSkeleton ? 3 : 0

            Shelf {
                width: status.width
                pending: true
                titlePending: true
            }
        }
    }

    // homeNotice: a quiet card with an alert, the message and a "Try again"
    // pill (styles.css 2925-2953).
    Rectangle {
        anchors.left: parent.left
        visible: !App.home.catalogSkeleton && App.home.catalogError !== ""
        width: Math.min(640, status.width)
        implicitHeight: noticeRow.implicitHeight + 2 * 14
        radius: 12
        color: Theme.surface
        border.width: 1
        border.color: Theme.stroke

        RowLayout {
            id: noticeRow

            x: 16
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - 2 * 16
            spacing: 12

            Icon {
                name: "alert"
                size: 16
                color: Theme.fgTertiary
            }

            AppText {
                Layout.fillWidth: true
                text: App.home.catalogError
                font: Theme.viewSubtitle
                color: Theme.fgSecondary
                wrapMode: Text.Wrap
            }

            NoticeButton {
                text: qsTr("Try again")
                onClicked: App.home.retryCatalog()
            }
        }
    }

    // .home-refresh-status: cached charts, 11px tertiary, with an inline
    // Refresh.
    Row {
        anchors.left: parent.left
        visible: !App.home.catalogSkeleton && App.home.catalogError === "" && App.home.catalogCached
        topPadding: 7
        spacing: 0

        AppText {
            text: qsTr("Showing cached charts. ")
            font: Theme.refreshStatus
            color: Theme.fgTertiary
        }

        LinkButton {
            text: qsTr("Refresh")
            labelFont: Theme.refreshStatus
            labelColor: Theme.fg
            onClicked: App.home.retryCatalog()
        }
    }

    // .home-notice-button: a 32px outlined pill, padded 0 14px, 13px 600;
    // the hover colour on hover.
    component NoticeButton: T.Button {
        id: noticeButton

        implicitHeight: 32
        implicitWidth: implicitContentWidth + leftPadding + rightPadding
        leftPadding: 14
        rightPadding: 14
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        font: Theme.settingsButtonLabel

        HoverHandler {
            cursorShape: Qt.PointingHandCursor
        }

        contentItem: AppText {
            text: noticeButton.text
            font: noticeButton.font
            color: Theme.fg
            verticalAlignment: Text.AlignVCenter
        }

        background: ButtonSurface {
            radius: height / 2
            border.width: 1
            border.color: Theme.stroke
            color: noticeButton.hovered ? Theme.hover : "transparent"
            focusShown: noticeButton.visualFocus
        }
    }
}
