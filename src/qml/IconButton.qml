import QtQuick
import org.kde.kirigami.primitives as Primitives

/// A small flat button that shows a theme icon.
Rectangle {
    id: root

    property alias icon: image.source
    property color iconColor: "white"
    property string text
    signal clicked

    implicitWidth: 24
    implicitHeight: 24
    radius: 4
    color: mouse.pressed ? "#60808080" : mouse.containsMouse ? "#40808080" : "transparent"
    border.width: activeFocus ? 1 : 0
    border.color: iconColor
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.onPressAction: clicked()
    Keys.onSpacePressed: clicked()
    Keys.onReturnPressed: clicked()

    Primitives.Icon {
        id: image
        anchors.centerIn: parent
        width: 16
        height: 16
        isMask: true
        color: root.iconColor
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        onClicked: root.clicked()
    }
}
