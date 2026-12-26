import QtQuick
import org.kde.kirigami.primitives as Primitives
import org.kde.layershell as LayerShell
import org.kde.pipewire as PipeWire
import org.kde.taskmanager as TaskManager
import Peeksable

/**
 * One floating preview.
 *
 * It is a layer-shell surface on the overlay layer: the only layer KWin stacks above a focused
 * fullscreen window. `origin` is its position on its screen.
 */
Window {
    id: root

    required property string previewId
    required property string windowId
    required property string appName
    required property string sourceTitle
    required property var sourceIcon
    required property rect savedGeometry
    required property string screenName
    required property bool minimized

    readonly property int minimumSize: 120
    readonly property int minimizedSize: 44
    /// Part of a preview that always stays on the screen, so that it can be dragged back.
    readonly property int reachable: 40

    property point origin: Qt.point(savedGeometry.x, savedGeometry.y)
    property real previewWidth: savedGeometry.width
    property real aspect: savedGeometry.width / savedGeometry.height
    property bool changingScreen: false
    /// The screen the surface belongs to. Not `screen`: Qt changes that by itself as soon as the
    /// preview is dragged partly onto another screen, while `origin` still refers to this one.
    property var home: findScreen(screenName)

    function findScreen(name) {
        const screens = Qt.application.screens;
        return screens.find(screen => screen.name === name) ?? screens[0];
    }

    function clamp(value, low, high) {
        return Math.max(low, Math.min(high, value));
    }

    /// Saves the position, moving to another screen if the preview was dropped there.
    function settle() {
        const centerX = home.virtualX + origin.x + width / 2;
        const centerY = home.virtualY + origin.y + height / 2;
        const target = Qt.application.screens.find(s => centerX >= s.virtualX && centerX < s.virtualX + s.width
                                                        && centerY >= s.virtualY && centerY < s.virtualY + s.height) ?? home;
        const x = clamp(origin.x + home.virtualX - target.virtualX, reachable - width, target.width - reachable);
        const y = clamp(origin.y + home.virtualY - target.virtualY, 0, target.height - reachable);
        // A layer-shell surface belongs to one screen for life: it has to be mapped again to change it.
        changingScreen = target.name !== home.name;
        home = target;
        origin = Qt.point(Math.round(x), Math.round(y));
        changingScreen = false;
        Previews.setGeometry(previewId, target.name,
                             Qt.rect(origin.x, origin.y, Math.round(previewWidth), Math.round(previewWidth / aspect)));
    }

    visible: windowId !== "" && !Previews.hidden && !changingScreen
    screen: home
    onVisibleChanged: {
        if (!visible) {
            screen = home; // so that it is mapped on the right one next time
        }
    }
    onHomeChanged: screen = home
    width: minimized ? minimizedSize : Math.round(previewWidth)
    height: minimized ? minimizedSize : Math.round(previewWidth / aspect)
    color: "#202326"
    title: sourceTitle

    LayerShell.Window.scope: "peeksable-preview"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop | LayerShell.Window.AnchorLeft
    LayerShell.Window.margins: ({ left: root.origin.x, top: root.origin.y, right: 0, bottom: 0 })
    // Ignore panels, and never take the keyboard away from the window being worked in.
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.activateOnShow: false

    Component.onCompleted: {
        // The screen may be smaller than when the position was saved.
        origin = Qt.point(clamp(origin.x, reachable - width, home.width - reachable),
                          clamp(origin.y, 0, home.height - reachable));
    }

    Primitives.Icon {
        anchors.centerIn: parent
        width: root.minimized ? 28 : 48
        height: width
        source: root.sourceIcon ?? "view-preview"
    }

    // Unloading ends the stream, so a hidden or minimized preview costs nothing.
    Loader {
        anchors.fill: parent
        active: root.visible && !root.minimized
        sourceComponent: PipeWire.PipeWireSourceItem {
            nodeId: request.nodeId
            onStreamSizeChanged: {
                if (streamSize.width > 0 && streamSize.height > 0) {
                    root.aspect = streamSize.width / streamSize.height;
                }
            }

            TaskManager.ScreencastingRequest {
                id: request
                uuid: root.windowId
            }
        }
    }

    MouseArea {
        id: dragArea

        property point pressOrigin
        property point grab
        property real travelX
        property real travelY
        property bool moved

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: pressed && moved ? Qt.ClosedHandCursor : Qt.ArrowCursor
        onPressed: mouse => {
            pressOrigin = root.origin;
            grab = Qt.point(mouse.x, mouse.y);
            travelX = travelY = 0;
            moved = false;
            tracker.start();
        }
        onReleased: {
            if (moved) {
                root.settle();
            } else if (root.minimized) {
                Previews.setMinimized(root.previewId, false);
            }
        }
        onCanceled: root.settle()

        DragTracker {
            id: tracker
            active: dragArea.containsMouse || dragArea.pressed
            onMoved: (dx, dy) => {
                // The real pointer stops at the edges of the desktop, so its travel has to as well.
                const left = root.home.virtualX + dragArea.pressOrigin.x + dragArea.grab.x;
                const top = root.home.virtualY + dragArea.pressOrigin.y + dragArea.grab.y;
                dragArea.travelX = root.clamp(dragArea.travelX + dx, -left, root.screen.desktopAvailableWidth - left);
                dragArea.travelY = root.clamp(dragArea.travelY + dy, -top, root.screen.desktopAvailableHeight - top);
                dragArea.moved = dragArea.moved || Math.hypot(dragArea.travelX, dragArea.travelY) >= 4;
                if (dragArea.moved) {
                    root.origin = Qt.point(Math.round(dragArea.pressOrigin.x + dragArea.travelX),
                                           Math.round(dragArea.pressOrigin.y + dragArea.travelY));
                    root.update();
                }
            }
        }
    }

    Rectangle {
        id: header

        readonly property bool shown: !root.minimized && (dragArea.containsMouse || hover.hovered || resizeArea.containsMouse || resizeArea.pressed)

        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 28
        visible: shown
        color: "#c0202326"

        HoverHandler { id: hover }

        Text {
            anchors { left: parent.left; right: buttons.left; verticalCenter: parent.verticalCenter; margins: 8 }
            text: root.sourceTitle
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: "white"
            font.pixelSize: 12
        }

        Row {
            id: buttons
            anchors { right: parent.right; verticalCenter: parent.verticalCenter; rightMargin: 2 }

            IconButton {
                icon: "window-minimize"
                text: qsTr("Minimize preview")
                onClicked: Previews.setMinimized(root.previewId, true)
            }
            IconButton {
                icon: "window-close"
                text: qsTr("Remove preview")
                onClicked: Previews.remove(root.previewId)
            }
        }
    }

    // The top left corner stays put while resizing, so ordinary pointer positions are reliable here.
    MouseArea {
        id: resizeArea

        property real startWidth
        property point start

        anchors { right: parent.right; bottom: parent.bottom }
        width: 20
        height: 20
        visible: !root.minimized
        hoverEnabled: true
        cursorShape: Qt.SizeFDiagCursor
        onPressed: mouse => {
            startWidth = root.previewWidth;
            start = mapToItem(null, mouse.x, mouse.y);
        }
        onPositionChanged: mouse => {
            if (pressed) {
                const now = mapToItem(null, mouse.x, mouse.y);
                const grow = Math.max(now.x - start.x, (now.y - start.y) * root.aspect);
                const smallest = root.minimumSize * Math.max(1, root.aspect);
                const largest = Math.min(root.home.width, root.home.height * root.aspect);
                root.previewWidth = root.clamp(startWidth + grow, smallest, largest);
            }
        }
        onReleased: root.settle()
        onCanceled: root.settle()

        Canvas {
            anchors.fill: parent
            visible: header.shown
            onPaint: {
                const context = getContext("2d");
                context.fillStyle = "#c0ffffff";
                context.moveTo(width - 3, height - 14);
                context.lineTo(width - 3, height - 3);
                context.lineTo(width - 14, height - 3);
                context.fill();
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: "#80808080"
    }
}
