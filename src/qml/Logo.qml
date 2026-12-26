import QtQuick

/// The logo. It has the same shapes as the icon in data/, drawn here so that they can move: change both.
Item {
    id: root

    /// How far the head is up: 0 is out of sight, 1 is as in the icon.
    property real peek: 1
    /// The same for the hands.
    property real hold: 1
    /// Where the eyes look: from -1, left, to 1, right.
    property real look: 1
    /// 0 is open, 1 is closed.
    property real blink: 0

    readonly property color ink: "#17224d"
    /// The icon is drawn on a grid of 128 by 128.
    readonly property real unit: width / 128

    implicitWidth: 128
    implicitHeight: width

    component Eye: Rectangle {
        y: 9.5 * root.unit
        width: 25 * root.unit
        height: width
        radius: width / 2
        color: "white"
        transform: Scale {
            origin.y: 12.5 * root.unit
            yScale: 1 - 0.92 * root.blink
        }

        Rectangle {
            x: (6 + 2.5 * root.look) * root.unit
            y: 5 * root.unit
            width: 13 * root.unit
            height: width
            radius: width / 2
            color: root.ink

            Rectangle {
                x: 6.8 * root.unit
                y: 1.9 * root.unit
                width: 4 * root.unit
                height: width
                radius: width / 2
                color: "white"
            }
        }
    }

    component Hand: Rectangle {
        y: 52 * root.unit
        width: 17 * root.unit
        height: 16 * root.unit
        radius: 8 * root.unit
        color: root.ink
        scale: root.hold
    }

    component Line: Rectangle {
        x: 12 * root.unit
        height: 6 * root.unit
        radius: 3 * root.unit
    }

    Rectangle {
        anchors { fill: parent; margins: 8 * root.unit }
        radius: 28 * root.unit
        gradient: Gradient {
            GradientStop { position: 0; color: "#4cc9f0" }
            GradientStop { position: 1; color: "#3a56e8" }
        }
    }

    // Someone behind the window, cut off below its upper edge.
    Item {
        width: parent.width
        height: 75 * root.unit
        clip: true

        Rectangle {
            x: 36 * root.unit
            y: (29 + 36 * (1 - root.peek)) * root.unit
            width: 56 * root.unit
            height: 64 * root.unit
            radius: width / 2
            color: root.ink

            Eye { x: 2.5 * root.unit }
            Eye { x: 28.5 * root.unit }
        }
    }

    Rectangle {
        x: 19 * root.unit
        y: 62 * root.unit
        width: 90 * root.unit
        height: 48 * root.unit
        radius: 10 * root.unit
        color: root.ink
        opacity: 0.22
    }

    Rectangle {
        x: 19 * root.unit
        y: 59 * root.unit
        width: 90 * root.unit
        height: 48 * root.unit
        radius: 10 * root.unit
        color: "white"

        Rectangle {
            width: parent.width
            height: 14 * root.unit
            topLeftRadius: parent.radius
            topRightRadius: parent.radius
            color: "#d5defc"
        }
        Line { y: 22 * root.unit; width: 42 * root.unit; color: "#4d7bea" }
        Line { y: 33 * root.unit; width: 62 * root.unit; color: "#c3cff8" }
    }

    Hand { x: 24 * root.unit }
    Hand { x: 87 * root.unit }
}
