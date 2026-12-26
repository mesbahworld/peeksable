import QtQuick
import org.kde.taskmanager as TaskManager
import Peeksable

Item {
    id: root

    property bool startInBackground: false

    function openWindow() {
        mainWindow.asynchronous = false; // finishes at once if it is still loading behind the splash screen
        mainWindow.active = true;
        const window = mainWindow.item;
        window.show();
        window.raise();
        window.requestActivate();
        bringForward.restart();
    }

    function organize(layout) {
        Previews.hidden = false;
        for (const screen of Qt.application.screens) {
            const geometry = Qt.rect(screen.virtualX, screen.virtualY, screen.width, screen.height);
            Previews.arrange(layout, screen.name, Desktop.freeArea(screen.name, geometry));
        }
    }

    Component.onCompleted: {
        Previews.windows = windowList;
        if (!startInBackground) {
            splash.active = true;
            mainWindow.asynchronous = true;
            mainWindow.active = true;
        }
    }

    TaskManager.TasksModel {
        id: windowList
        groupMode: TaskManager.TasksModel.GroupDisabled
        sortMode: TaskManager.TasksModel.SortAlpha
        filterByVirtualDesktop: false
        filterByActivity: false
        filterByScreen: false
    }

    Connections {
        target: Remote
        function onOpenRequested() {
            if (splash.item) {
                splash.item.finish();
            } else {
                root.openWindow();
            }
        }
        function onToggleRequested() { Previews.hidden = !Previews.hidden; }
        function onOrganizeRequested(layout) { root.organize(layout); }
    }

    Instantiator {
        id: previews
        model: Previews
        delegate: Preview {
            onPlaced: restack.restart()
        }
        onObjectAdded: restack.restart()
    }

    Connections {
        target: Previews
        function onRowsMoved() { restack.restart(); }
    }

    // KWin puts a surface in front whenever it appears, so the order is applied after every change.
    Timer {
        id: restack
        interval: 120
        onTriggered: {
            const rects = [];
            for (let i = previews.count - 1; i >= 0; --i) {
                const preview = previews.objectAt(i);
                if (preview?.visible) {
                    rects.push(preview.surfaceRect());
                }
            }
            if (rects.length > 1) {
                Desktop.raise(rects);
            }
        }
    }

    Loader {
        id: splash
        active: false
        source: "Splash.qml"
        onLoaded: item.show()
    }

    Connections {
        target: splash.item
        function onFinished() { root.openWindow(); }
        function onClosing() { Qt.callLater(() => splash.active = false); }
    }

    // Loaded by name and only when needed: its controls are not even read from disk before that.
    Loader {
        id: mainWindow
        active: false
        source: "MainWindow.qml"
    }

    Connections {
        target: mainWindow.item
        function onClosing() { Qt.callLater(() => mainWindow.active = false); }
        function onOrganizeRequested(layout) { root.organize(layout); }
    }

    Binding {
        target: mainWindow.item
        property: "windows"
        value: windowList
    }

    // KWin may refuse to activate a window that is already open behind others. Opening it anew always works.
    Timer {
        id: bringForward
        interval: 250
        onTriggered: {
            if (mainWindow.item && !mainWindow.item.active) {
                mainWindow.item.hide();
                mainWindow.item.show();
            }
        }
    }
}
