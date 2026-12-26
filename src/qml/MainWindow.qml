import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import Peeksable

/// The main window: which windows have a preview, how those are arranged, and the settings.
Controls.ApplicationWindow {
    id: root

    /// Running windows, a TaskManager.TasksModel.
    property var windows
    readonly property string ownAppId: "io.github.mesbahworld.peeksable"

    signal organizeRequested(int layout)

    width: 520
    height: 680
    minimumWidth: 420
    minimumHeight: 400
    title: qsTr("Previews")

    Shortcut {
        sequences: [StandardKey.Close]
        onActivated: root.close()
    }
    Shortcut {
        sequences: [StandardKey.Quit]
        onActivated: Remote.quit()
    }

    component Titles: ColumnLayout {
        property alias title: titleLabel.text
        property alias subtitle: subtitleLabel.text

        spacing: 0
        Controls.Label {
            id: titleLabel
            Layout.fillWidth: true
            elide: Text.ElideRight
            textFormat: Text.PlainText
        }
        Controls.Label {
            id: subtitleLabel
            Layout.fillWidth: true
            elide: Text.ElideRight
            textFormat: Text.PlainText
            font: Kirigami.Theme.smallFont
            opacity: 0.7
        }
    }

    component RowButton: Controls.ToolButton {
        display: Controls.AbstractButton.IconOnly
        Controls.ToolTip.text: text
        Controls.ToolTip.visible: hovered
        Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
    }

    header: Controls.TabBar {
        id: tabs
        Controls.TabButton { text: qsTr("Previews") }
        Controls.TabButton { text: qsTr("Settings") }
    }

    StackLayout {
        anchors.fill: parent
        currentIndex: tabs.currentIndex

        Controls.ScrollView {
            id: scroll
            contentWidth: availableWidth

            ColumnLayout {
                width: scroll.availableWidth
                spacing: Kirigami.Units.smallSpacing

                RowLayout {
                    Layout.margins: Kirigami.Units.largeSpacing
                    Layout.bottomMargin: 0
                    enabled: Previews.count > 0

                    Kirigami.Heading {
                        Layout.fillWidth: true
                        level: 3
                        text: qsTr("Floating previews")
                    }
                    Controls.Button {
                        icon.name: Previews.hidden ? "view-visible" : "view-hidden"
                        text: Previews.hidden ? qsTr("Show") : qsTr("Hide")
                        onClicked: Previews.hidden = !Previews.hidden
                    }
                    Controls.Button {
                        icon.name: "window-minimize"
                        text: qsTr("Minimize All")
                        onClicked: Previews.setAllMinimized(true)
                    }
                    Controls.Button {
                        icon.name: "window-maximize"
                        text: qsTr("Restore All")
                        onClicked: Previews.setAllMinimized(false)
                    }
                }

                Controls.Label {
                    Layout.fillWidth: true
                    Layout.leftMargin: Kirigami.Units.largeSpacing
                    Layout.rightMargin: Kirigami.Units.largeSpacing
                    wrapMode: Text.WordWrap
                    opacity: 0.7
                    text: Previews.count === 0 ? qsTr("None yet. Click a window below to add its preview.")
                                               : qsTr("The first one is in front. Drag the handles to change the order.")
                }

                ListView {
                    id: previewList
                    Layout.fillWidth: true
                    Layout.preferredHeight: contentHeight
                    interactive: false
                    model: Previews
                    moveDisplaced: Transition {
                        NumberAnimation { properties: "y"; duration: Kirigami.Units.shortDuration }
                    }

                    // The drag handle lifts the row out of its delegate, so it needs one more item around it.
                    // It also looks for a variable called index, which required properties would hide.
                    delegate: Item {
                        id: slot

                        readonly property string previewId: model.previewId
                        readonly property string appName: model.appName
                        readonly property bool minimized: model.minimized
                        readonly property bool waiting: model.windowId === ""

                        width: ListView.view.width
                        height: row.implicitHeight

                        Controls.ItemDelegate {
                            id: row
                            width: slot.width
                            down: false
                            hoverEnabled: false

                            contentItem: RowLayout {
                                spacing: Kirigami.Units.largeSpacing

                                Kirigami.ListItemDragHandle {
                                    listItem: row
                                    listView: previewList
                                    Accessible.name: qsTr("Change order")
                                    onMoveRequested: (oldIndex, newIndex) => Previews.move(oldIndex, newIndex)
                                }
                                Kirigami.Icon {
                                    implicitWidth: Kirigami.Units.iconSizes.medium
                                    implicitHeight: Kirigami.Units.iconSizes.medium
                                    source: model.sourceIcon ?? "view-preview"
                                }
                                Titles {
                                    Layout.fillWidth: true
                                    title: model.sourceTitle
                                    subtitle: slot.waiting ? qsTr("Waiting for %1 to open").arg(slot.appName)
                                                           : slot.minimized ? qsTr("%1, minimized").arg(slot.appName) : slot.appName
                                }
                                RowButton {
                                    visible: !slot.waiting
                                    icon.name: slot.minimized ? "window-maximize" : "window-minimize"
                                    text: slot.minimized ? qsTr("Restore") : qsTr("Minimize")
                                    onClicked: {
                                        if (slot.minimized) {
                                            Previews.hidden = false;
                                        }
                                        Previews.setMinimized(slot.previewId, !slot.minimized);
                                    }
                                }
                                RowButton {
                                    icon.name: "edit-delete-remove"
                                    text: qsTr("Remove")
                                    onClicked: Previews.remove(slot.previewId)
                                }
                            }
                        }
                    }
                }

                Kirigami.Heading {
                    Layout.margins: Kirigami.Units.largeSpacing
                    Layout.bottomMargin: 0
                    level: 3
                    text: qsTr("Organize")
                }
                Flow {
                    Layout.fillWidth: true
                    Layout.leftMargin: Kirigami.Units.largeSpacing
                    Layout.rightMargin: Kirigami.Units.largeSpacing
                    spacing: Kirigami.Units.smallSpacing
                    enabled: Previews.count > 0

                    Repeater {
                        model: [
                            { layout: Arranger.Right, icon: "align-horizontal-right", text: qsTr("Right Edge") },
                            { layout: Arranger.Left, icon: "align-horizontal-left", text: qsTr("Left Edge") },
                            { layout: Arranger.Bottom, icon: "align-vertical-bottom", text: qsTr("Bottom Edge") },
                            { layout: Arranger.Top, icon: "align-vertical-top", text: qsTr("Top Edge") },
                            { layout: Arranger.Grid, icon: "view-grid", text: qsTr("Grid") },
                            { layout: Arranger.Stack, icon: "object-order-front", text: qsTr("Stack") }
                        ]
                        delegate: Controls.Button {
                            required property var modelData
                            icon.name: modelData.icon
                            text: modelData.text
                            onClicked: root.organizeRequested(modelData.layout)
                        }
                    }
                }

                Kirigami.Heading {
                    Layout.margins: Kirigami.Units.largeSpacing
                    Layout.bottomMargin: 0
                    level: 3
                    text: qsTr("Open windows")
                }
                Repeater {
                    model: root.windows
                    delegate: Controls.ItemDelegate {
                        id: entry

                        required property var model
                        readonly property string windowId: String(model.WinIdList?.[0] ?? "")

                        Layout.fillWidth: true
                        visible: windowId !== "" && model.AppId !== root.ownAppId && !model.IsExcludedFromCapture
                                 && !Previews.boundWindows.includes(windowId)
                        text: qsTr("Add a preview of %1").arg(model.display ?? "")
                        Accessible.role: Accessible.Button
                        onClicked: {
                            const screen = root.screen;
                            const geometry = Qt.rect(screen.virtualX, screen.virtualY, screen.width, screen.height);
                            Previews.addWindow(windowId, screen.name, Desktop.freeArea(screen.name, geometry));
                        }

                        contentItem: RowLayout {
                            spacing: Kirigami.Units.largeSpacing

                            Kirigami.Icon {
                                implicitWidth: Kirigami.Units.iconSizes.medium
                                implicitHeight: Kirigami.Units.iconSizes.medium
                                source: entry.model.decoration
                            }
                            Titles {
                                Layout.fillWidth: true
                                title: entry.model.display ?? ""
                                subtitle: entry.model.AppName ?? ""
                            }
                            Kirigami.Icon {
                                implicitWidth: Kirigami.Units.iconSizes.small
                                implicitHeight: Kirigami.Units.iconSizes.small
                                source: "list-add"
                            }
                        }
                    }
                }
                Item { implicitHeight: Kirigami.Units.largeSpacing }
            }
        }

        Kirigami.FormLayout {
            Layout.margins: Kirigami.Units.largeSpacing

            Item {
                Kirigami.FormData.label: qsTr("Minimized previews")
                Kirigami.FormData.isSection: true
            }
            RowLayout {
                Kirigami.FormData.label: qsTr("Opacity:")

                Controls.Slider {
                    id: opacitySlider
                    from: 0.2
                    to: 1
                    stepSize: 0.05
                    value: Settings.iconOpacity
                    Accessible.name: qsTr("Opacity")
                    onValueChanged: Settings.iconOpacity = value
                }
                Controls.Label {
                    Layout.minimumWidth: percent.width
                    text: Math.round(opacitySlider.value * 100) + "%"
                    TextMetrics { id: percent; text: "100%" }
                }
            }
            Controls.Switch {
                Kirigami.FormData.label: qsTr("Glow:")
                text: qsTr("Make the icons easier to find")
                Accessible.name: qsTr("Glow")
                checked: Settings.iconGlow
                onToggled: Settings.iconGlow = checked
            }

            Item {
                Kirigami.FormData.label: qsTr("Peeksable")
                Kirigami.FormData.isSection: true
            }
            Controls.Switch {
                Kirigami.FormData.label: qsTr("Start at login:")
                text: qsTr("In the background, with your previews")
                Accessible.name: qsTr("Start at login")
                checked: Settings.autostart
                onToggled: Settings.autostart = checked
            }
            RowLayout {
                Kirigami.FormData.label: qsTr("Hide or show previews:")

                Controls.Label {
                    text: GlobalShortcut.text || qsTr("No shortcut")
                    font.bold: true
                }
                Controls.Button {
                    text: qsTr("Change…")
                    onClicked: Qt.openUrlExternally("systemsettings:kcm_keys")
                }
            }
        }
    }

    footer: Controls.ToolBar {
        RowLayout {
            anchors.fill: parent

            Controls.Label {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.smallSpacing
                elide: Text.ElideRight
                opacity: 0.7
                text: qsTr("Closing this window keeps the previews. Click the tray icon to return.")
            }
            Controls.Button {
                icon.name: "application-exit"
                text: qsTr("Quit")
                onClicked: Remote.quit()
            }
        }
    }
}
