import QtQuick
import org.kde.taskmanager as TaskManager
import Peeksable

Item {
    id: root

    function choose() {
        picker.active = true;
        picker.item.show();
        picker.item.raise();
        picker.item.requestActivate();
    }

    Component.onCompleted: {
        Previews.windows = windowList;
        if (Previews.count === 0) {
            choose();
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
        function onChooseRequested() { root.choose(); }
        function onToggleRequested() { Previews.hidden = !Previews.hidden; }
    }

    Instantiator {
        model: Previews
        delegate: Preview {}
    }

    // Created on demand, and destroyed when closed, to keep the idle footprint small.
    Loader {
        id: picker
        active: false
        sourceComponent: Picker {
            windows: windowList
            onClosing: Qt.callLater(() => picker.active = false)
        }
    }
}
