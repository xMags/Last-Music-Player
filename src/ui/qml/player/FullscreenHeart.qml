import QtQuick
import LastMusicPlayer

// Likes the song, or saves the radio station, in the full-screen player.
FullscreenButton {
    id: heart

    iconName: App.playerBar.liked ? "heart-fill" : "heart"
    iconSize: 22
    active: App.playerBar.liked
    Accessible.name: App.playerBar.likeText
    onClicked: {
        if (!App.playerBar.liked)
            App.effects.heartLiked(heart)
        App.playerBar.toggleLike()
    }
}
