import QtQuick
import QtQuick.Shapes

// One filled outline of a built-in addon's logo.
ShapePath {
    id: part

    required property string outline

    strokeColor: "transparent"
    fillColor: "white"

    PathSvg { path: part.outline }
}
