import QtQuick
import LastMusicPlayer

// In place of results: nothing was found, or the search failed.
Column {
    id: message

    readonly property bool failed: App.search.state === "error"

    topPadding: 72
    bottomPadding: 72

    Icon {
        anchors.horizontalCenter: parent.horizontalCenter
        name: message.failed ? "alert" : "browse"
        size: 40
        color: Theme.accentColor
    }

    AppText {
        width: parent.width
        topPadding: 16
        horizontalAlignment: Text.AlignHCenter
        text: message.failed ? qsTr("Search unavailable") : qsTr("No results for \"%1\"").arg(App.search.query)
        font: Theme.stateTitle
        color: Theme.fg
        wrapMode: Text.Wrap
    }

    AppText {
        width: Math.min(360, parent.width - 40)
        anchors.horizontalCenter: parent.horizontalCenter
        topPadding: 6
        bottomPadding: 16
        horizontalAlignment: Text.AlignHCenter
        text: message.failed ? App.search.errorText : qsTr("Try another song, artist, album, or music link.")
        font: Theme.stateText
        color: Theme.fgSecondary
        wrapMode: Text.Wrap
    }

    AppButton {
        anchors.horizontalCenter: parent.horizontalCenter
        visible: message.failed
        variant: AppButton.Accent
        text: qsTr("Retry")
        onClicked: App.search.search(App.search.query)
    }
}
