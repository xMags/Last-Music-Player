import QtQuick
import LastMusicPlayer

// The ground of an artist's, a playlist's, an album's or a genre's page: its picture at the
// top end, melting into a page that has a hint of the picture's colour. It fills the part of the page
// that is seen, behind everything else, and gives the rest its colours (`look`); the frame
// around the page finds it in PageHeadings. An album's own cover stands before its words
// instead, over a faint wash.
Item {
    id: root

    // The picture, as CollectionCover takes it.
    property string coverStyle: "image"
    property url artworkUrl
    property silkLook silk
    property string artworkId: ""
    property var collage: []
    property string mood: ""
    // The colour the page has a hint of; the picture's own while this is transparent.
    property color tint: "transparent"
    property bool pending: false
    // The drawing for a missing picture is a portrait.
    property bool person: false
    // An album's or a podcast's page.
    property bool album: false

    // How far the page is scrolled, and the height it is seen in.
    required property real scrolled
    required property real viewHeight

    // What the page's bar covers of its top.
    readonly property int barHeight: Theme.titleBarHeight + Theme.pageBarHeight
    readonly property real pictureSide:
        Math.min(width, Math.max(300, viewHeight * 0.7 * (album ? 0.8 : 1)))
    readonly property pageLook look: Theme.pageLook(rimColour, Theme.page, Theme.dark)
    // The window's own buttons stand on the picture, and white shows better there.
    readonly property bool lightCaptions: look.hasDarkPicture && !album
        && scrolled <= melt.height * 0.3

    readonly property color rimColour: {
        if (Theme.highContrast)
            return "transparent"
        if (tint.a > 0)
            return tint
        return coverStyle === "silk" ? silk.body : shades.rim
    }

    function announce() {
        if (root.visible)
            PageHeadings.ground = root
        else
            root.withdraw()
    }

    function withdraw() {
        if (PageHeadings.ground === root)
            PageHeadings.ground = null
    }

    Component.onCompleted: root.announce()
    Component.onDestruction: root.withdraw()
    onVisibleChanged: root.announce()

    CoverShades {
        id: shades

        source: root.coverStyle === "collage" && root.collage.length > 0 ? root.collage[0] : root.artworkUrl
        standIn: root.pending ? "" : Theme.placeholderArt(root.artworkId, root.person)
    }

    CollectionCover {
        id: picture

        width: root.pictureSide
        height: root.pictureSide
        radius: 0
        person: root.person
        coverStyle: root.coverStyle
        source: root.artworkUrl
        silk: root.silk
        artworkId: root.artworkId
        collage: root.collage
        mood: root.mood
        tint: root.tint
        moving: melt.visible
        pending: root.pending
    }

    ShaderEffectSource {
        id: drawn

        // A power of two, so that every smaller copy of it is exact.
        readonly property int texels: root.pictureSide * Screen.devicePixelRatio > 1024 ? 2048 : 1024
        // The soft copy is read from so small a copy that these many span the picture.
        readonly property int softTexels: 8

        width: root.pictureSide
        height: root.pictureSide
        visible: false
        sourceItem: picture
        textureSize: Qt.size(texels, texels)
        hideSource: true
        mipmap: true
        smooth: true
    }

    ShaderEffect {
        id: melt

        // Read by the shader, by name.
        readonly property ShaderEffectSource source: drawn
        readonly property color ground: root.look.ground
        readonly property color deep: root.look.deep
        readonly property size itemSize: Qt.size(width, height)
        readonly property real side: root.pictureSide
        readonly property real softTexels: drawn.softTexels
        readonly property real softLevel: Math.log2(drawn.texels / drawn.softTexels)
        readonly property real isMirrored: Direction.mirrored ? 1 : 0
        readonly property real isWash: root.album ? 1 : 0

        // Comes in once the picture is there.
        property real arrival: picture.ready ? 1 : 0

        width: root.width
        height: root.pictureSide * 1.29
        // It moves slower than the page and fades away.
        y: (Motion.reduced ? 0 : Math.min(root.scrolled, height) * 0.7) - root.scrolled
        opacity: arrival * Math.max(0, 1 - root.scrolled / (height * 0.62))
        visible: opacity > 0 && !Theme.highContrast
        fragmentShader: "qrc:/qt/qml/LastMusicPlayer/shaders/picturemelt.frag.qsb"

        Behavior on arrival {
            enabled: !Motion.reduced
            NumberAnimation { duration: Motion.coverShades; easing: Motion.ease }
        }
    }
}
