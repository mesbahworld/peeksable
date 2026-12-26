pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami.primitives as Primitives
import org.kde.layershell as LayerShell
import org.kde.pipewire as PipeWire
import org.kde.taskmanager as TaskManager
import Peeksable

/**
 * One floating preview, or its icon while minimized.
 *
 * It is a layer-shell surface on the overlay layer: the only layer KWin stacks above a focused
 * fullscreen window. `origin` is its position on its screen, not counting the glow around an icon.
 */
Window {
    id: root

    required property string previewId
    required property string windowId
    required property string appName
    required property string sourceTitle
    required property var sourceIcon
    required property rect savedGeometry
    required property point iconPosition
    required property string screenName
    required property bool minimized

    readonly property int minimumSize: 120
    /// Part of a preview that always stays on the screen, so that it can be dragged back.
    readonly property int reachable: minimized ? Previews.iconSize : 40
    readonly property int halo: minimized && Settings.iconGlow ? 20 : 0
    readonly property int contentWidth: minimized ? Previews.iconSize : Math.round(previewWidth)
    readonly property int contentHeight: minimized ? Previews.iconSize : Math.round(previewWidth / aspect)

    /// The screen the surface belongs to. Not `screen`: Qt changes that by itself as soon as the
    /// preview is dragged partly onto another screen, while `origin` still refers to this one.
    readonly property var home: findScreen(screenName)
    property point origin
    property real previewWidth
    property real streamAspect: 0
    readonly property real aspect: streamAspect > 0 ? streamAspect : savedGeometry.width / savedGeometry.height
    property bool changingScreen: false

    /// What the pointer is doing: "", "move", "left" or "right" (resizing by that corner).
    property string gesture: ""
    property point startOrigin
    property real startWidth
    property point grab
    property point travel
    property bool moved

    /// The surface has moved, appeared or changed its size.
    signal placed

    function findScreen(name) {
        const screens = Qt.application.screens;
        return screens.find(screen => screen.name === name) ?? screens[0];
    }

    function clamp(value, low, high) {
        return Math.max(low, Math.min(high, value));
    }

    /// The whole surface, in the coordinates of the desktop.
    function surfaceRect() {
        return Qt.rect(home.virtualX + origin.x - halo, home.virtualY + origin.y - halo, width, height);
    }

    /// Goes where the store says.
    function sync() {
        if (gesture !== "") {
            return;
        }
        previewWidth = savedGeometry.width;
        const x = minimized ? iconPosition.x : savedGeometry.x;
        const y = minimized ? iconPosition.y : savedGeometry.y;
        // The screen may be smaller than when the position was saved.
        origin = Qt.point(clamp(x, reachable - contentWidth, home.width - reachable), clamp(y, 0, home.height - reachable));
        placed();
    }

    /// Saves the position, moving to another screen if the preview was dropped there.
    function settle() {
        const centerX = home.virtualX + origin.x + contentWidth / 2;
        const centerY = home.virtualY + origin.y + contentHeight / 2;
        const target = Qt.application.screens.find(s => centerX >= s.virtualX && centerX < s.virtualX + s.width
                                                        && centerY >= s.virtualY && centerY < s.virtualY + s.height) ?? home;
        const x = Math.round(clamp(origin.x + home.virtualX - target.virtualX, reachable - contentWidth, target.width - reachable));
        const y = Math.round(clamp(origin.y + home.virtualY - target.virtualY, 0, target.height - reachable));
        // A layer-shell surface belongs to one screen for life: it has to be mapped again to change it.
        changingScreen = target.name !== home.name;
        if (minimized) {
            Previews.setIconPosition(previewId, target.name, Qt.point(x, y));
        } else {
            Previews.setGeometry(previewId, target.name, Qt.rect(x, y, contentWidth, contentHeight));
        }
        changingScreen = false;
        sync();
    }

    function beginGesture(kind, item, mouse) {
        const position = item.mapToItem(null, mouse.x, mouse.y);
        grab = Qt.point(position.x - halo, position.y - halo);
        startOrigin = origin;
        startWidth = previewWidth;
        travel = Qt.point(0, 0);
        moved = false;
        gesture = kind;
        tracker.start();
    }

    function continueGesture(dx, dy) {
        if (gesture === "") {
            return;
        }
        // The real pointer stops at the edges of the desktop, so its travel has to as well.
        const left = home.virtualX + startOrigin.x + grab.x;
        const top = home.virtualY + startOrigin.y + grab.y;
        travel = Qt.point(clamp(travel.x + dx, -left, screen.desktopAvailableWidth - left),
                          clamp(travel.y + dy, -top, screen.desktopAvailableHeight - top));
        // A click on an icon restores it, so leave room for a hand that is not quite still.
        moved = moved || Math.hypot(travel.x, travel.y) >= (minimized ? 10 : 4);
        if (!moved) {
            return;
        }
        if (gesture === "move") {
            origin = Qt.point(Math.round(startOrigin.x + travel.x), Math.round(startOrigin.y + travel.y));
        } else {
            const outwards = gesture === "left" ? -travel.x : travel.x;
            const smallest = minimumSize * Math.max(1, aspect);
            const largest = Math.min(home.width, home.height * aspect);
            previewWidth = clamp(startWidth + Math.max(outwards, travel.y * aspect), smallest, largest);
            if (gesture === "left") {
                origin = Qt.point(startOrigin.x + Math.round(startWidth) - contentWidth, startOrigin.y);
            }
        }
        update();
    }

    function endGesture(canceled) {
        if (gesture === "") {
            return;
        }
        const clicked = gesture === "move" && !moved && !canceled;
        gesture = "";
        if (clicked && minimized) {
            Previews.setMinimized(previewId, false);
        } else if (moved) {
            settle();
        }
    }

    visible: windowId !== "" && !Previews.hidden && !changingScreen
    screen: home
    width: contentWidth + 2 * halo
    height: contentHeight + 2 * halo
    color: "transparent"
    title: sourceTitle

    LayerShell.Window.scope: "peeksable-preview"
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    // While the left corner is dragged, the right edge has to stay where it is. Attaching the surface
    // to the right leaves that to KWin; changing position and size separately would make it shake.
    LayerShell.Window.anchors: LayerShell.Window.AnchorTop
                               | (gesture === "left" ? LayerShell.Window.AnchorRight : LayerShell.Window.AnchorLeft)
    LayerShell.Window.margins: ({
        left: gesture === "left" ? 0 : origin.x - halo,
        top: origin.y - halo,
        right: gesture === "left" ? home.width - startOrigin.x - Math.round(startWidth) : 0,
        bottom: 0
    })
    // Ignore panels, and never take the keyboard away from the window being worked in.
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.activateOnShow: false

    Component.onCompleted: sync()
    onSavedGeometryChanged: sync()
    onIconPositionChanged: sync()
    onHaloChanged: placed()
    onHomeChanged: {
        screen = home;
        sync();
    }
    onMinimizedChanged: {
        sync();
        if (minimized) {
            pulse.restart();
        }
    }
    onVisibleChanged: {
        if (visible) {
            placed();
        } else {
            screen = home; // so that it is mapped on the right one next time
        }
    }

    DragTracker {
        id: tracker
        // On from the moment the pointer enters, so that the start of a drag is not missed.
        active: hover.hovered || root.gesture !== ""
        onMoved: (dx, dy) => root.continueGesture(dx, dy)
    }

    Item {
        id: surface
        anchors.fill: parent

        HoverHandler { id: hover }

        // A glow that does not move costs nothing. It only pulses for a moment to show where the icon went.
        Item {
            id: glow
            anchors { fill: parent; margins: root.halo }
            visible: root.halo > 0

            // One layer is too faint to notice on a busy background.
            Repeater {
                model: 3
                Primitives.ShadowedRectangle {
                    anchors.fill: parent
                    radius: 12
                    color: "transparent"
                    shadow { size: root.halo; color: root.palette.highlight }
                }
            }

            SequentialAnimation {
                id: pulse
                loops: 3
                NumberAnimation { target: glow; property: "opacity"; to: 0.15; duration: 300 }
                NumberAnimation { target: glow; property: "opacity"; to: 1; duration: 300 }
            }
        }

        Rectangle {
            id: content

            anchors { fill: parent; margins: root.halo }
            radius: root.minimized ? 12 : 0
            color: "#202326"
            opacity: root.minimized && !hover.hovered && root.gesture === "" ? Settings.iconOpacity : 1

            Primitives.Icon {
                anchors.centerIn: parent
                width: root.minimized ? 32 : 48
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
                            root.streamAspect = streamSize.width / streamSize.height;
                            if (root.gesture === "") {
                                Previews.setGeometry(root.previewId, root.screenName,
                                                     Qt.rect(root.savedGeometry.x, root.savedGeometry.y, root.contentWidth, root.contentHeight));
                            }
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
                anchors.fill: parent
                cursorShape: root.gesture === "move" && root.moved ? Qt.ClosedHandCursor
                                                                   : root.minimized ? Qt.PointingHandCursor : Qt.ArrowCursor
                onPressed: mouse => root.beginGesture("move", dragArea, mouse)
                onReleased: root.endGesture(false)
                onCanceled: root.endGesture(true)
            }

            // Tells that the icon opens: a small mark in the corner, and all over it under the pointer.
            Rectangle {
                readonly property bool large: hover.hovered

                visible: root.minimized
                anchors { right: parent.right; bottom: parent.bottom }
                width: large ? parent.width : 18
                height: width
                radius: large ? 12 : 9
                color: large ? "#b0202326" : root.palette.highlight

                Primitives.Icon {
                    anchors.centerIn: parent
                    width: parent.large ? 28 : 14
                    height: width
                    source: "window-maximize"
                    isMask: true
                    color: "white"
                }
            }

            Rectangle {
                id: header

                anchors { left: parent.left; right: parent.right; top: parent.top }
                height: 28
                visible: !root.minimized && (hover.hovered || root.gesture !== "")
                color: "#c0202326"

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

            component ResizeCorner: MouseArea {
                id: corner

                required property bool atLeft

                anchors.bottom: parent.bottom
                width: 22
                height: 22
                visible: !root.minimized
                cursorShape: atLeft ? Qt.SizeBDiagCursor : Qt.SizeFDiagCursor
                onPressed: mouse => root.beginGesture(atLeft ? "left" : "right", corner, mouse)
                onReleased: root.endGesture(false)
                onCanceled: root.endGesture(true)

                Canvas {
                    anchors.fill: parent
                    visible: header.visible
                    transform: Scale { origin.x: 11; xScale: corner.atLeft ? -1 : 1 }
                    onPaint: {
                        const context = getContext("2d");
                        context.fillStyle = "#d0ffffff";
                        context.moveTo(19, 7);
                        context.lineTo(19, 19);
                        context.lineTo(7, 19);
                        context.fill();
                    }
                }
            }

            ResizeCorner { atLeft: true; anchors.left: parent.left }
            ResizeCorner { atLeft: false; anchors.right: parent.right }

            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                color: "transparent"
                border.color: root.halo > 0 ? root.palette.highlight : "#80808080"
                border.width: root.halo > 0 ? 2 : 1
            }
        }
    }
}
