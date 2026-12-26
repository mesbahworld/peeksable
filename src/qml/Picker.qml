import QtQuick
import org.kde.kirigami.primitives as Primitives
import org.kde.taskmanager as TaskManager
import Peeksable

/// The window in which the user chooses what to preview.
Window {
    id: root

    required property var windows
    readonly property string ownAppId: "io.github.mesbahworld.peeksable"

    width: 460
    height: 520
    minimumWidth: 320
    minimumHeight: 240
    title: qsTr("Choose Windows")
    color: palette.window

    component Row: Rectangle {
        id: row

        property alias icon: rowIcon.source
        property alias title: titleText.text
        property alias subtitle: subtitleText.text
        default property alias trailing: trailingItem.data
        signal activated

        width: ListView.view?.width ?? parent?.width ?? 0
        height: 48
        color: rowMouse.containsMouse || activeFocus ? Qt.alpha(palette.highlight, 0.18) : "transparent"
        activeFocusOnTab: true
        Accessible.name: title + ", " + subtitle
        Keys.onSpacePressed: activated()
        Keys.onReturnPressed: activated()

        MouseArea {
            id: rowMouse
            anchors.fill: parent
            hoverEnabled: true
            onClicked: row.activated()
        }
        Primitives.Icon {
            id: rowIcon
            anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
            width: 28
            height: 28
        }
        Column {
            anchors { left: rowIcon.right; right: trailingItem.left; margins: 12; verticalCenter: parent.verticalCenter }
            Text {
                id: titleText
                width: parent.width
                elide: Text.ElideRight
                textFormat: Text.PlainText
                color: palette.windowText
            }
            Text {
                id: subtitleText
                width: parent.width
                elide: Text.ElideRight
                textFormat: Text.PlainText
                color: palette.windowText
                opacity: 0.7
                font.pixelSize: 11
            }
        }
        Item {
            id: trailingItem
            anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
            width: 24
            height: 24
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        clip: true
        focus: true
        model: root.windows
        boundsBehavior: Flickable.StopAtBounds

        header: Text {
            width: ListView.view.width
            padding: 12
            wrapMode: Text.WordWrap
            color: root.palette.windowText
            text: list.count > 0 ? qsTr("Click a window to show or remove its floating preview.")
                                 : qsTr("No windows are open.")
        }

        delegate: Row {
            id: entry

            required property var model
            readonly property string windowId: String(model.WinIdList?.[0] ?? "")
            readonly property bool shown: Previews.boundWindows.includes(windowId)
            readonly property bool usable: windowId !== "" && model.AppId !== root.ownAppId && !model.IsExcludedFromCapture

            visible: usable
            height: usable ? 48 : 0
            icon: model.decoration
            title: model.display ?? ""
            subtitle: model.AppName ?? ""
            Accessible.role: Accessible.CheckBox
            Accessible.checked: shown
            onActivated: {
                if (shown) {
                    Previews.removeWindow(windowId);
                } else {
                    Previews.addWindow(windowId, root.screen.name, Qt.size(root.screen.width, root.screen.height));
                }
            }

            Rectangle {
                anchors.centerIn: parent
                width: 20
                height: 20
                radius: 4
                color: entry.shown ? root.palette.highlight : "transparent"
                border.color: entry.shown ? root.palette.highlight : Qt.alpha(root.palette.windowText, 0.5)

                Primitives.Icon {
                    anchors.centerIn: parent
                    width: 16
                    height: 16
                    visible: entry.shown
                    source: "checkmark"
                    isMask: true
                    color: root.palette.highlightedText
                }
            }
        }

        // Previews whose application is not running: they come back with it, or can be removed here.
        footer: Column {
            width: ListView.view.width

            Repeater {
                model: Previews
                delegate: Row {
                    id: waiting

                    required property string previewId
                    required property string windowId
                    required property string appName
                    required property string sourceTitle

                    visible: windowId === ""
                    height: visible ? 48 : 0
                    icon: "view-preview"
                    title: sourceTitle
                    subtitle: qsTr("Waiting for %1 to open").arg(appName)
                    onActivated: Previews.remove(previewId)

                    IconButton {
                        icon: "edit-delete-remove"
                        iconColor: root.palette.windowText
                        text: qsTr("Remove preview")
                        onClicked: Previews.remove(waiting.previewId)
                    }
                }
            }
        }
    }

    Shortcut {
        sequences: [StandardKey.Cancel, StandardKey.Close]
        onActivated: root.close()
    }
}
