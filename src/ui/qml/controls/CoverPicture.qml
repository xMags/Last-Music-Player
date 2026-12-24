import QtQuick

// A loaded picture filling the item like Image.PreserveAspectCrop, with
// rounded corners (shaders/roundedcover.frag). `picture` only loads the
// picture and stays hidden; its opacity is followed here.
ShaderEffect {
    id: root

    required property Image picture
    property real radius: 0

    readonly property real itemAspect: width > 0 && height > 0 ? width / height : 1
    readonly property real pictureAspect: picture.implicitWidth > 0 && picture.implicitHeight > 0
        ? picture.implicitWidth / picture.implicitHeight : itemAspect

    // Read by the shader, by name.
    property Image source: picture
    property size itemSize: Qt.size(width, height)
    property real cornerRadius: Math.min(root.radius, width / 2, height / 2)
    property size cropScale: pictureAspect > itemAspect ? Qt.size(itemAspect / pictureAspect, 1)
                                                        : Qt.size(1, pictureAspect / itemAspect)

    visible: picture.status === Image.Ready && picture.opacity > 0
    opacity: picture.opacity
    fragmentShader: "qrc:/qt/qml/LastMusicPlayer/shaders/roundedcover.frag.qsb"
}
