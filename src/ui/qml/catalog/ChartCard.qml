import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A chart's card: the catalogue's own picture, which carries the chart's name, or
// one of ours with the name written over its foot. It answers the pointer as
// every card does (CardFrame).
T.AbstractButton {
    id: card

    // Ours, for a chart without a picture.
    property url artSource
    property url artworkUrl
    property string name: ""
    property string kindLabel: ""

    // The address of a picture that could not load.
    property string failedArtwork
    readonly property bool showsOurs: card.artworkUrl.toString() === ""
                                      || card.artworkUrl.toString() === card.failedArtwork

    implicitWidth: 184
    implicitHeight: 184
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: card.kindLabel === "" ? card.name : card.name + ", " + card.kindLabel

    HoverHandler {
        id: pointer

        cursorShape: Qt.PointingHandCursor
    }

    contentItem: Item {
        CardFrame {
            anchors.fill: parent
            hovered: card.hovered
            pointerAt: pointer.point.position
            radius: Theme.radius2xl

            ArtTile {
                anchors.fill: parent
                source: card.showsOurs ? card.artSource : card.artworkUrl
                artworkId: "chart:" + card.name
                radius: Theme.radius2xl
                onPictureMissingChanged: {
                    if (pictureMissing && !card.showsOurs)
                        card.failedArtwork = card.artworkUrl.toString()
                }
            }

            // Darkens the foot of the picture, so the name reads over any of them.
            Rectangle {
                anchors.fill: parent
                anchors.topMargin: parent.height * 0.45
                visible: card.showsOurs
                bottomLeftRadius: Theme.radius2xl
                bottomRightRadius: Theme.radius2xl
                gradient: Gradient {
                    GradientStop { position: 0; color: Qt.rgba(6 / 255, 10 / 255, 22 / 255, 0) }
                    GradientStop { position: 0.45; color: Qt.rgba(6 / 255, 10 / 255, 22 / 255, 0.5) }
                    GradientStop { position: 1; color: Qt.rgba(6 / 255, 10 / 255, 22 / 255, 0.78) }
                }
            }
        }

        FocusRing {
            anchors.fill: parent
            shown: card.visualFocus
            controlRadius: Theme.radius2xl
        }

        Column {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            anchors.bottomMargin: 13
            spacing: 2
            visible: card.showsOurs

            AppText {
                width: parent.width
                visible: card.kindLabel !== ""
                text: card.kindLabel
                font.pixelSize: 12
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                color: Qt.rgba(1, 1, 1, 0.85)
            }

            AppText {
                width: parent.width
                text: card.name
                font.family: Theme.fontDisplay
                font.pixelSize: 19
                font.weight: Font.Bold
                font.letterSpacing: Theme.letterSpacing(-19 * 0.02)
                lineHeight: 1.08
                maximumLineCount: 2
                wrapMode: Text.Wrap
                elide: Text.ElideRight
                color: "white"
            }
        }
    }

    // Arrives in the page cascade when the page has just opened.
    CascadeIn {
        target: card.contentItem
    }
}
