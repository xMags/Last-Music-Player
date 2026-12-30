pragma Singleton

import QtQuick

// What the frame around the pages knows of the one on show: its PageHeading and its
// PictureGround, each null for a page without one. They set themselves here; they are Items
// here, as both need this file.
QtObject {
    property Item current: null
    property Item ground: null
}
