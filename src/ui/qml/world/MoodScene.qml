import QtQuick
import LastMusicPlayer

// The moving scene of a mood: the sea at sunset, rain on a window, a stage.
LivePicture {
    id: scene

    // The mood's object among the tiles, which every name for that mood shares.
    required property string mood
    // Colours the scene of a mood that has none of its own. Read by the shader, by name.
    property color tint: "teal"

    readonly property list<string> drawn: ["chill", "commute", "energize", "feel-good", "focus", "gaming",
        "party", "romance", "sad", "sleep", "workout"]
    readonly property string sceneName: scene.drawn.includes(scene.mood) ? scene.mood
        : scene.mood === "monsoon" ? "sad" : "any"

    fragmentShader: "qrc:/qt/qml/LastMusicPlayer/shaders/moods/" + scene.sceneName + ".frag.qsb"
}
