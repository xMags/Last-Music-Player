pragma Singleton

import QtQuick

// The PageHeading of the page on show, or null for a page without one. PageHeading sets it
// and PageBar reads it. It is an Item here, as PageHeading itself needs this file.
QtObject {
    property Item current: null
}
