pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import LastMusicPlayer

// Draws one icon from the Icons table, scaled from its 24 x 24 view box to
// `size`. Parts with their own colour (device logos) keep it; the rest use
// `color`.
Item {
    id: root

    required property string name
    property real size: 16
    property color color: Theme.fg

    // Icons that point along the reading direction: turned around when the
    // app reads from right to left. Playback symbols and all others stay.
    readonly property bool followsReading: ["chevron", "open", "logout", "list", "queue", "queue-add",
        "playlist-add", "volume", "player-queue",
        "player-volume", "player-volume-half", "player-volume-low", "player-volume-mute"].includes(root.name)
    readonly property bool turned: Direction.mirrored && root.followsReading

    readonly property int partCount: Icons.partCount(root.name)

    implicitWidth: size
    implicitHeight: size

    Shape {
        width: Icons.viewBoxSize
        height: Icons.viewBoxSize
        scale: root.size / Icons.viewBoxSize
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        // The icon as it is drawn is mirrored, after a rotation set on it: a
        // chevron turned to point down still points down.
        transform: [
            Scale {
                origin.x: root.size / 2
                xScale: root.turned ? -1 : 1
            },
            Rotation {
                origin.x: root.size / 2
                origin.y: root.size / 2
                angle: root.turned ? -2 * root.rotation : 0
            }
        ]

        // One path per part, of Icons.maxParts at most.
        IconShapePath { part: Icons.part(root.name, 0); tint: root.color }
        IconShapePath { part: Icons.part(root.name, 1); tint: root.color }

        // Few icons have more than two: the paths for the rest are made for those only.
        Loader {
            active: root.partCount > 2

            sourceComponent: Shape {
                preferredRendererType: Shape.CurveRenderer

                IconShapePath { part: Icons.part(root.name, 2); tint: root.color }
                IconShapePath { part: Icons.part(root.name, 3); tint: root.color }
                IconShapePath { part: Icons.part(root.name, 4); tint: root.color }
            }
        }
    }
}
