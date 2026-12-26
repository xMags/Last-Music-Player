pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Countries on their way: cards of CountryCard's size with its faces, its name
// and the line under it.
Item {
    id: root

    required property int columns
    required property int spacing
    property int rowCount: 4

    readonly property int cardPadding: 16
    readonly property int faceSize: 40
    readonly property int faceOverlap: 12
    readonly property int nameHeight: 22

    implicitWidth: 760
    implicitHeight: cards.implicitHeight

    SkeletonGroup {
        anchors.fill: parent
        bandColor: Theme.surface

        Grid {
            id: cards

            columns: root.columns
            spacing: root.spacing

            Repeater {
                model: root.columns * root.rowCount

                Rectangle {
                    id: card

                    width: (root.width - root.spacing * (root.columns - 1)) / root.columns
                    height: 2 * root.cardPadding + root.faceSize + 12 + root.nameHeight
                        + Theme.lineHeightCardSubtitle
                    radius: 14
                    color: Theme.surface
                    border.width: 1
                    border.color: Theme.stroke

                    Item {
                        id: inside

                        anchors.fill: parent
                        anchors.margins: root.cardPadding

                        Row {
                            anchors.left: parent.left
                            spacing: -root.faceOverlap

                            Repeater {
                                model: 3

                                // The ring parts a face from the one it overlaps.
                                Rectangle {
                                    width: root.faceSize
                                    height: root.faceSize
                                    radius: width / 2
                                    color: Theme.surface

                                    Skeleton {
                                        anchors.fill: parent
                                        anchors.margins: 2
                                        radius: width / 2
                                    }
                                }
                            }
                        }

                        Skeleton {
                            anchors.left: parent.left
                            y: root.faceSize + 12 + (root.nameHeight - height) / 2
                            width: inside.width * 0.56
                            height: 12
                            radius: 6
                            strong: true
                        }

                        Skeleton {
                            anchors.left: parent.left
                            y: root.faceSize + 12 + root.nameHeight + (Theme.lineHeightCardSubtitle - height) / 2
                            width: inside.width * 0.82
                            height: 10
                            radius: 5
                        }
                    }
                }
            }
        }
    }
}
