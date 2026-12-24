pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// Melometa, the addon every copy of the app has: what it does over a wall of
// covers, and its switch. Switched off or paused, the card is grey.
Item {
    id: card

    readonly property bool quiet: !App.addons.melometaOn
    readonly property color ink: AddonsStyle.melometaInk
    readonly property color fill: Theme.highContrast ? Theme.surface
        : quiet ? AddonsStyle.melometaQuiet : AddonsStyle.melometa
    // From this width on, the wall alone leaves the words readable.
    readonly property int roomyWidth: 842
    readonly property int shadeInWidth: 160

    implicitHeight: Math.max(252, heading.implicitHeight + 22 + words.implicitHeight + 2 * 28)

    component Ability: Rectangle {
        id: ability

        required property string iconName
        required property string label

        implicitWidth: abilityRow.implicitWidth + 11 + 13
        implicitHeight: 32
        radius: 16
        color: Theme.highContrast ? "transparent" : card.quiet ? Qt.rgba(0, 0, 0, 0.16) : Qt.rgba(1, 1, 1, 0.14)
        border.width: 1
        border.color: Theme.highContrast ? Theme.stroke : Qt.rgba(1, 1, 1, 0.18)

        RowLayout {
            id: abilityRow

            anchors.left: parent.left
            anchors.leftMargin: 11
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            Icon {
                name: ability.iconName
                size: 16
                color: card.ink
            }

            AppText {
                text: ability.label
                font: Theme.chipLabel
                color: card.ink
            }
        }
    }

    AppRectangularShadow {
        anchors.fill: parent
        visible: !Theme.highContrast
        offset.y: 14
        blur: 34
        radius: face.radius
        color: Qt.alpha(card.fill, 0.22)
    }

    Rectangle {
        id: face

        anchors.fill: parent
        radius: 20
        color: card.fill
        border.width: Theme.highContrast ? 1 : 0
        border.color: Theme.stroke
    }

    CoverWall {
        id: wall

        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        visible: !Theme.highContrast && card.width >= width
        covers: App.addons.covers
        quiet: card.quiet
        fill: card.fill
        radius: face.radius
    }

    // On a narrower card the words come nearer to the bright covers.
    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        width: 560
        visible: wall.visible && opacity > 0
        opacity: Math.max(0, Math.min(1, (card.roomyWidth - card.width) / card.shadeInWidth))
        rotation: card.LayoutMirroring.enabled ? 180 : 0
        radius: face.radius
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: card.fill }
            GradientStop { position: 0.6; color: card.fill }
            GradientStop { position: 1; color: Qt.alpha(card.fill, 0) }
        }
    }

    RowLayout {
        id: heading

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 28
        anchors.leftMargin: 30
        anchors.rightMargin: 30
        spacing: 18

        Item {
            Layout.preferredWidth: 64
            Layout.preferredHeight: 64

            AppRectangularShadow {
                anchors.fill: parent
                offset.y: 8
                blur: 20
                radius: tile.radius
                color: Qt.rgba(0, 0, 0, 0.28)
            }

            DiagonalGradient {
                id: tile

                anchors.fill: parent
                radius: 18
                startColor: card.quiet ? AddonsStyle.globeQuietStart : AddonsStyle.globeStart
                endColor: card.quiet ? AddonsStyle.globeQuietEnd : AddonsStyle.globeEnd
            }

            Icon {
                anchors.centerIn: parent
                name: "globe"
                size: 34
                color: "white"
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            AppText {
                Layout.fillWidth: true
                text: qsTr("Melometa")
                font: Theme.viewTitle
                lineHeight: 38
                lineHeightMode: Text.FixedHeight
                color: card.ink
                horizontalAlignment: Text.AlignLeft
                elide: Text.ElideRight
                Accessible.role: Accessible.Heading
            }

            AppText {
                Layout.fillWidth: true
                text: qsTr("Built in")
                font: Theme.viewSubtitle
                lineHeight: 20
                lineHeightMode: Text.FixedHeight
                color: Qt.alpha(card.ink, card.quiet ? 0.92 : 0.78)
                horizontalAlignment: Text.AlignLeft
                elide: Text.ElideRight
            }
        }

        Rectangle {
            Layout.alignment: Qt.AlignTop
            implicitWidth: melometaSwitch.implicitWidth + 2 * 7
            implicitHeight: melometaSwitch.implicitHeight + 2 * 7
            radius: height / 2
            color: Theme.highContrast ? "transparent"
                : card.quiet ? Qt.rgba(0, 0, 0, 0.55) : Qt.rgba(4 / 255, 28 / 255, 35 / 255, 0.72)

            SettingsSwitch {
                id: melometaSwitch

                anchors.centerIn: parent
                checkable: false
                enabled: !App.addons.paused
                checked: App.addons.melometaOn
                onColor: card.ink
                onKnobColor: card.fill
                offColor: "transparent"
                offBorderColor: card.ink
                offKnobColor: card.ink
                focusColor: card.ink
                Accessible.role: Accessible.CheckBox
                Accessible.name: qsTr("Melometa")
                Accessible.checkable: true
                Accessible.checked: checked
                onClicked: App.addons.setMelometaOn(!checked)
            }
        }
    }

    ColumnLayout {
        id: words

        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: 30
        anchors.bottomMargin: 28
        width: Math.min(430, card.width - 2 * 30)
        spacing: 16

        AppText {
            Layout.fillWidth: true
            text: qsTr("Search and browse music from around the world.")
            font.family: Theme.fontText
            font.pixelSize: 17
            font.weight: Font.Medium
            lineHeight: 25
            lineHeightMode: Text.FixedHeight
            color: card.ink
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.Wrap
        }

        Flow {
            Layout.fillWidth: true
            spacing: 8

            Ability { iconName: "browse"; label: qsTr("Search") }
            Ability { iconName: "home"; label: qsTr("Home") }
            Ability { iconName: "lyrics"; label: qsTr("Lyrics") }
            Ability { iconName: "picture"; label: qsTr("Covers") }
        }
    }
}
