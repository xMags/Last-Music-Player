pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Downloads all of a page's songs; pressed again while they are on their way it stops them,
// and once all are on this PC it removes them. It is gone when none of them can be downloaded.
PageAction {
    id: control

    required property TrackListModel songs

    readonly property string step: songs.count > 0 && App.offline.markRevision >= 0
        ? App.offline.collectionDownloadState(songs) : ""
    readonly property bool busy: step === "pending"
    readonly property bool stored: step === "done"

    signal downloadRequested()

    visible: step !== ""
    iconName: stored ? "check" : busy ? "" : "download"
    label: stored ? qsTr("Remove download") : busy ? qsTr("Cancel download") : qsTr("Download")

    onClicked: {
        if (control.stored)
            removeQuestion.open()
        else if (control.busy)
            App.offline.stopCollectionDownload(control.songs)
        else
            control.downloadRequested()
    }

    Loader {
        anchors.centerIn: parent
        active: control.busy
        sourceComponent: DownloadRing {
            size: control.iconSize
            color: control.look.text
        }
    }

    ConfirmDialog {
        id: removeQuestion

        title: qsTr("Remove these songs from this PC?")
        description: qsTr("They will no longer play without internet. You can download them again later.")
        confirmLabel: qsTr("Remove")
        danger: true
        onConfirmed: App.offline.removeCollectionDownload(control.songs)
    }
}
