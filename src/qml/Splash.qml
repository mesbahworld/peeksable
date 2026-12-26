import QtQuick
import org.kde.kirigami.primitives as Primitives
import org.kde.layershell as LayerShell

/// Greets for a moment while the main window loads. It never takes the focus, and a click skips it.
Window {
    id: root

    /// Time for the main window. This one fades out and then hides itself.
    signal finished()

    readonly property int shadow: 40
    property bool started: false
    property bool leaving: false

    function finish() {
        if (leaving) {
            return;
        }
        leaving = true;
        intro.stop();
        outro.start();
        finished();
    }

    width: 340 + 2 * shadow
    height: 296 + 2 * shadow
    color: "transparent"
    title: "Peeksable"

    LayerShell.Window.scope: "peeksable-splash"
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.anchors: LayerShell.Window.AnchorNone // in the middle
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone
    LayerShell.Window.activateOnShow: false
    LayerShell.Window.wantsToBeOnActiveScreen: true

    // Starting earlier would lose the beginning of the animation.
    onFrameSwapped: {
        if (!started) {
            started = true;
            intro.start();
        }
    }

    // The main window opens even if this one never gets to draw.
    Timer {
        interval: 3000
        running: true
        onTriggered: root.finish()
    }

    Item {
        id: card
        anchors.fill: parent
        opacity: 0
        scale: 0.94
        // Fades as one picture, or the head would show through the window it hides behind.
        layer.enabled: opacity < 1

        Primitives.ShadowedRectangle {
            anchors { fill: parent; margins: root.shadow }
            radius: 28
            color: "#121a38"
            border { width: 1; color: "#2c3a70" }
            shadow { size: root.shadow; yOffset: 6; color: "#80000000" }

            Logo {
                id: logo
                anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 28 }
                width: 160
                peek: 0
                hold: 0
            }

            Text {
                id: name
                anchors { horizontalCenter: parent.horizontalCenter; top: logo.bottom; topMargin: 8 }
                text: "Peeksable"
                color: "white"
                font { pixelSize: 30; weight: Font.DemiBold }
            }

            Text {
                anchors { horizontalCenter: parent.horizontalCenter; top: name.bottom; topMargin: 4 }
                text: qsTr("Keep an eye on every window")
                color: "#b4c0ee"
                font.pixelSize: 14
            }

            MouseArea {
                anchors.fill: parent
                onClicked: root.finish()
            }
        }
    }

    SequentialAnimation {
        id: intro

        ParallelAnimation {
            NumberAnimation { target: card; property: "opacity"; to: 1; duration: 180 }
            NumberAnimation { target: card; property: "scale"; to: 1; duration: 220; easing.type: Easing.OutCubic }
        }
        NumberAnimation { target: logo; property: "hold"; to: 1; duration: 160; easing.type: Easing.OutBack }
        NumberAnimation { target: logo; property: "peek"; to: 1; duration: 340; easing.type: Easing.OutBack }
        PauseAnimation { duration: 100 }
        NumberAnimation { target: logo; property: "look"; to: -1; duration: 130; easing.type: Easing.InOutQuad }
        PauseAnimation { duration: 150 }
        NumberAnimation { target: logo; property: "look"; to: 1; duration: 130; easing.type: Easing.InOutQuad }
        NumberAnimation { target: logo; property: "blink"; to: 1; duration: 60 }
        NumberAnimation { target: logo; property: "blink"; to: 0; duration: 80 }
        PauseAnimation { duration: 250 }
        ScriptAction { script: root.finish() }
    }

    SequentialAnimation {
        id: outro
        NumberAnimation { target: card; property: "opacity"; to: 0; duration: 160 }
        ScriptAction { script: root.close() }
    }
}
