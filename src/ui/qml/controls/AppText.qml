import QtQuick
import LastMusicPlayer

// The text item of the whole app. Text below 20 px is drawn by Windows' own
// rasteriser (main.cpp), hinted to the pixel grid: with the Qt kit's text
// fixes it comes out in grayscale with DirectWrite's contrast and gamma
// correction, as crisp as the system's own text and with no coloured edges,
// so it also reads cleanly on a see-through backdrop. Larger text is drawn
// from its outlines on the GPU, which keeps big curves smooth.
Text {
    id: appText

    // The size asked for, in pixels; a size in points is 4/3 px (Qt uses 96
    // logical dots per inch).
    readonly property real requestedPixelSize: appText.font.pixelSize > 0 ? appText.font.pixelSize : appText.font.pointSize * 4 / 3

    // Text aligns by its own first letter; read from right to left, all of it
    // starts at the right edge, Latin names too.
    horizontalAlignment: Direction.mirrored ? Text.AlignLeft : undefined

    renderType: appText.requestedPixelSize < 20 ? Text.NativeRendering : Text.CurveRendering

    // Qt lists only Regular and Bold for Segoe UI Variable and draws any
    // other weight as one of them (600 comes out Bold); the font's wght axis
    // draws the exact weight. Theme fonts set the axis already; this keeps
    // it in step when an item sets font.weight itself. Other fonts are left
    // alone: their axes, if any, come from the theme.
    function syncWeightAxis() {
        if (!appText.font.family.startsWith("Segoe UI Variable"))
            return
        const weight = appText.font.weight
        if (appText.font.variableAxes.wght !== weight)
            appText.font.variableAxes = { "wght": weight }
    }

    // Indic scripts, Japanese and Chinese come from other fonts, whose hints
    // break up at these sizes: jagged diagonals, and strokes one pixel thin.
    // Text holding any of them is drawn without hinting, which keeps it
    // smooth; all other text stays on the pixel grid.
    readonly property bool hintsBadly: /[\u0900-\u0DFF\u2E80-\uA4CF\uD840-\uD88F\uF900-\uFAFF\uFF00-\uFFEF]/.test(appText.text)

    function syncHinting() {
        const wanted = appText.hintsBadly ? Font.PreferNoHinting : Font.PreferVerticalHinting
        if (appText.font.hintingPreference !== wanted)
            appText.font.hintingPreference = wanted
    }
    onHintsBadlyChanged: appText.syncHinting()
    onFontChanged: {
        appText.syncWeightAxis()
        appText.syncHinting()
    }
    Component.onCompleted: {
        appText.syncWeightAxis()
        appText.syncHinting()
    }
}
