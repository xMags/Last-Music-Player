import QtQuick
import QtQuick.Controls
import LastMusicPlayer

// Saves the playing station or takes it off the saved ones; not there while a song plays.
IconButton {
    id: heart

    visible: App.playerBar.live && App.playerBar.likeable
    iconSize: 20
    iconName: App.playerBar.liked ? "player-heart-fill" : "player-heart"
    active: App.playerBar.liked
    ink: Theme.fg
    Accessible.name: App.playerBar.likeText
    ToolTip.visible: hovered
    ToolTip.text: App.playerBar.likeText
    ToolTip.delay: 500
    onClicked: {
        if (!App.playerBar.liked)
            App.effects.heartLiked(heart)
        App.playerBar.toggleLike()
    }
}
