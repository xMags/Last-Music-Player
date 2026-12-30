import QtQuick
import LastMusicPlayer

// The heart of a Library song row.
IconButton {
    id: heart

    required property SongButton song

    visible: song.likeable
    iconName: song.liked ? "heart-fill" : "heart"
    active: song.liked
    shape: IconButton.Square
    iconSize: 14
    Accessible.name: song.liked ? qsTr("Remove from Liked Songs") : qsTr("Add to Liked Songs")
    onClicked: {
        if (!heart.song.liked)
            App.effects.heartLiked(heart)
        heart.song.likeRequested()
    }
}
