"""Test windows. Usage: fixture.py source|fullscreen [title [colour]]

source      an ordinary 1200x800 window: green (or the given colour) left, red right, with a moving blue block
fullscreen  a fullscreen window in one flat colour
"""
import sys

from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlApplicationEngine

SOURCE = """
import QtQuick
Window {
    id: root
    property int n: 0
    visible: true; width: 1200; height: 800; color: "#ff0000"
    title: Qt.application.arguments[2] ?? "peek source"
    onWidthChanged: console.warn("RESIZED", width, height)
    onHeightChanged: console.warn("RESIZED", width, height)
    Timer { interval: 50; running: true; repeat: true; onTriggered: root.n++ }
    Rectangle { width: 600; height: 800; color: Qt.application.arguments[3] ?? "#00ff00" }
    Rectangle { x: (root.n * 40) % 1000; y: 300; width: 200; height: 200; color: "#0000ff" }
}
"""
FULLSCREEN = """
import QtQuick
Window { visible: true; visibility: Window.FullScreen; title: "peek fullscreen"; color: "#204060"
    onActiveChanged: console.warn(active ? "ACTIVE" : "INACTIVE") }
"""

role = sys.argv[1]
app = QGuiApplication(sys.argv)
app.setDesktopFileName("peeksable-test-" + role)
engine = QQmlApplicationEngine()
engine.loadData((SOURCE if role == "source" else FULLSCREEN).encode())
sys.exit(app.exec())
