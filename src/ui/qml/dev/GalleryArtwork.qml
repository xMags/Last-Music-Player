pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Cover tiles with and without a picture, and the loading skeletons.
Column {
    id: root

    // The gallery's view model, for the sample chart cards.
    property var model: null

    spacing: 32

    GallerySection {
        width: root.width
        title: qsTr("Artwork")

        Row {
            anchors.left: parent.left
            spacing: 20

            ArtTile {
                width: 160
                height: 160
                source: "qrc:/qt/qml/LastMusicPlayer/dev/sample-cover.png"
                artworkId: "sample-cover"
                radius: Theme.radiusXl
                shadow: true
            }

            ArtTile {
                width: 160
                height: 160
                artworkId: "Midnight Drive"
                radius: Theme.radiusXl
            }

            ArtTile {
                width: 160
                height: 160
                artworkId: "Ocean Avenue"
                radius: Theme.radiusXl
            }

            ArtTile {
                width: 160
                height: 160
                artworkId: "Round cover"
                radius: width / 2
            }

            ArtTile {
                width: 240
                height: 240
                artworkId: "Full size"
                radius: Theme.radius2xl
                shadow: true
            }
        }
    }

    GallerySection {
        width: root.width
        title: qsTr("Missing artwork")

        Repeater {
            model: [220, 160, 36]

            Flow {
                id: sizeRow

                required property int modelData

                width: root.width
                spacing: 20

                // Some of the covers and portraits, at the sizes the app shows.
                Repeater {
                    model: ["Velvet Sky", "Summer Haze", "Deep Water", "Lanterns", "First Snow", "Golden Hour"]

                    ArtTile {
                        required property string modelData

                        width: sizeRow.modelData
                        height: sizeRow.modelData
                        artworkId: modelData
                        radius: Theme.radiusMd
                    }
                }

                Repeater {
                    model: ["Ines Duarte", "Kojo Mensah", "Jon Berg", "Theo Vance"]

                    ArtTile {
                        required property string modelData

                        width: sizeRow.modelData
                        height: sizeRow.modelData
                        artworkId: modelData
                        radius: width / 2
                    }
                }
            }
        }
    }

    GallerySection {
        width: root.width
        title: qsTr("Genres")

        Flow {
            width: root.width
            spacing: 20

            Repeater {
                model: ["genres/pop", "genres/ghazal", "genres/techno", "genres/unknown-genre",
                    "objects/tamil", "objects/holiday", "objects/any-name"]

                ArtTile {
                    required property string modelData

                    source: "image://placeholder/" + modelData
                    radius: Theme.radiusXl
                }
            }
        }

        // Wide enough for the name beside the object, and too narrow for it.
        Repeater {
            model: [300, 170]

            Flow {
                id: tiles

                required property int modelData

                width: root.width
                spacing: 12

                Repeater {
                    model: root.model ? root.model.sampleTiles : null

                    CategoryTile {
                        width: tiles.modelData
                    }
                }
            }
        }
    }

    GallerySection {
        width: root.width
        title: qsTr("Mixes and playlists")

        Flow {
            width: root.width
            spacing: 20

            Repeater {
                model: ["daily-1", "daily-2", "daily-3", "daily-4", "daily-5", "on-repeat", "discover-weekly",
                    "time-capsule", "fresh-finds", "discovery-mix", "braid", "knot", "rings", "twist",
                    "liked-songs", "most-played", "recently-added"]

                ArtTile {
                    required property string modelData

                    source: "image://placeholder/mixes/" + modelData
                    radius: Theme.radiusXl
                }
            }
        }
    }

    GallerySection {
        width: root.width
        title: qsTr("Chart cards")

        Flow {
            width: parent.width
            spacing: 20

            Repeater {
                model: root.model ? root.model.sampleCharts : null

                ChartCard {
                    required artSource
                    required artworkUrl
                    required name
                    required kindLabel
                }
            }
        }
    }

    GallerySection {
        width: root.width
        title: qsTr("Loading skeletons")

        SkeletonRows {
            width: parent.width
            rows: 3
            heading: true
        }

        SkeletonGrid {
            width: parent.width
            rowCount: 1
        }
    }
}
