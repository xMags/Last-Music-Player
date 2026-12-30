pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// What a page tells about its artist, playlist or album: two lines, the rest after "More",
// and who wrote it and took the picture, where they ask for it.
Column {
    id: notes

    required property pageLook look
    property string text: ""
    property bool pending: false
    property string articleUrl: ""
    property string photoCredit: ""
    property bool expanded: false

    readonly property int linesAtFirst: 2

    visible: text !== "" || pending || credits.visible
    spacing: 4

    // Other notes start closed.
    onTextChanged: notes.expanded = false

    Column {
        width: parent.width
        visible: notes.pending && notes.text === ""

        Repeater {
            model: [1, 0.6]

            SkeletonLine {
                required property real modelData

                width: parent.width
                font: body.font
                lineHeight: body.lineHeight
                lineHeightMode: Text.FixedHeight
                barWidth: width * modelData
            }
        }
    }

    AppText {
        id: body

        width: parent.width
        visible: notes.text !== ""
        text: notes.text
        font: Theme.body
        lineHeight: Math.round(font.pixelSize * 1.45)
        lineHeightMode: Text.FixedHeight
        color: notes.look.quiet
        wrapMode: Text.Wrap
        maximumLineCount: notes.expanded ? 10000 : notes.linesAtFirst
        elide: Text.ElideRight
    }

    Flow {
        id: credits

        width: parent.width
        visible: more.visible || article.visible || photo.visible
        spacing: 14

        LinkButton {
            id: more

            visible: notes.text !== "" && (body.truncated || notes.expanded)
            text: notes.expanded ? qsTr("Show less") : qsTr("More")
            labelFont: Theme.collectionInfoStrong
            labelColor: notes.look.text
            focusColor: notes.look.text
            onClicked: notes.expanded = !notes.expanded
        }

        LinkButton {
            id: article

            visible: notes.articleUrl !== ""
            text: qsTr("Read on Wikipedia")
            labelFont: Theme.collectionInfo
            labelColor: notes.look.quiet
            focusColor: notes.look.text
            onClicked: Qt.openUrlExternally(notes.articleUrl)
        }

        AppText {
            id: photo

            visible: notes.photoCredit !== ""
            width: Math.min(implicitWidth, parent.width)
            text: qsTr("Photo: %1").arg(notes.photoCredit)
            font: Theme.collectionInfo
            color: notes.look.quiet
            elide: Text.ElideRight
        }
    }
}
