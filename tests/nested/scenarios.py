"""The scenarios run.sh runs inside a nested KWin session."""
import json
import os
import subprocess
import sys
import threading
import time
import traceback
from pathlib import Path

import dbus
from PySide6.QtGui import QImage

HERE = Path(__file__).parent
OUT = Path(os.environ["OUT"])
CONFIG = OUT / "config/peeksable/previews.json"
BACKGROUND = 0xFF204060
ENV = os.environ | {"QT_QPA_PLATFORM": "wayland", "QT_FORCE_STDERR_LOGGING": "1"}
result = open(OUT / "result.txt", "w", buffering=1)
processes = []


def check(name, ok, detail=""):
    print("ok   " if ok else "FAIL ", name, detail, file=result)


def start(log, *command):
    process = subprocess.Popen(command, env=ENV, stdout=open(OUT / f"{log}.log", "a"), stderr=subprocess.STDOUT)
    processes.append(process)
    return process


def source(title="peek source", platform="wayland"):
    return start("source", "env", f"QT_QPA_PLATFORM={platform}", "python3", HERE / "fixture.py", "source", title)


def fullscreen():
    return start("fullscreen", "python3", HERE / "fixture.py", "fullscreen")


def pointer(*commands):
    return subprocess.run(["fakepointer", *map(str, commands)], env=ENV, check=True)


def screenshot(name=None):
    read, write = os.pipe()
    data = bytearray()

    def reader():
        while block := os.read(read, 1 << 20):
            data.extend(block)

    thread = threading.Thread(target=reader)
    thread.start()
    kwin = dbus.SessionBus().get_object("org.kde.KWin", "/org/kde/KWin/ScreenShot2")
    meta = kwin.CaptureWorkspace({}, dbus.types.UnixFd(write), dbus_interface="org.kde.KWin.ScreenShot2")
    os.close(write)
    thread.join()
    os.close(read)
    image = QImage(bytes(data), int(meta["width"]), int(meta["height"]), int(meta["stride"]),
                   QImage.Format(int(meta["format"]))).convertToFormat(QImage.Format.Format_RGB32)
    if name:
        image.save(str(OUT / f"{name}.png"))
    return image


def preview_rect(image, background=BACKGROUND):
    """Bounding box (x, y, width, height) of everything that is not the fullscreen window."""
    width, height, stride = image.width(), image.height(), image.bytesPerLine()
    data, pixel = bytes(image.constBits()), background.to_bytes(4, "little")
    empty = pixel * width
    rows = [y for y in range(height) if data[y * stride:y * stride + 4 * width] != empty]
    if not rows:
        return None
    row = data[rows[len(rows) // 2] * stride:][:4 * width]
    columns = [x for x in range(width) if row[4 * x:4 * x + 4] != pixel]
    return (columns[0], rows[0], columns[-1] - columns[0] + 1, rows[-1] - rows[0] + 1) if columns else None


def wait_for(condition, timeout=6.0):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if value := condition():
            return value
        time.sleep(0.1)
    return None


def settled_rect():
    """The preview's rectangle once KWin's opening animation is over and the stream has set its shape."""
    previous = [None]

    def same_twice():
        found = preview_rect(screenshot())
        if found and found == previous[0]:
            return found
        previous[0] = found
        time.sleep(0.3)
    return wait_for(same_twice)


def visible_at(rect, tolerance=1):
    """Waits until the preview is where it should be; returns where it is."""
    def matches():
        found = preview_rect(screenshot())
        return found if found and all(abs(a - b) <= tolerance for a, b in zip(found, rect)) else None
    return wait_for(matches) or preview_rect(screenshot("unexpected"))


def saved():
    return json.loads(CONFIG.read_text())


def configure(x=100, y=100, width=480, height=320, screen="Virtual-0", **extra):
    CONFIG.parent.mkdir(parents=True, exist_ok=True)
    preview = {"id": "one", "appId": "peeksable-test-source", "appName": "Source", "title": "peek source",
               "screen": screen, "x": x, "y": y, "width": width, "height": height, "minimized": False}
    CONFIG.write_text(json.dumps({"version": 1, "hidden": False, "previews": [preview | extra]}))


def peeksable():
    return start("peeksable", "peeksable")


def has_pixels(image, rect):
    """Whether the preview shows the source: green on the left and red on the right."""
    x, y, width, height = rect
    row = y + height // 5
    return image.pixel(x + width // 8, row) == 0xFF00FF00 and image.pixel(x + width * 7 // 8, row) == 0xFFFF0000


def shows_source(rect):
    return bool(wait_for(lambda: has_pixels(screenshot(), rect)))


def is_live(rect, frames=5):
    """How many of a few screenshots in a row differ inside the preview."""
    seen = set()
    for _ in range(frames):
        part = screenshot().copy(*rect)  # has to outlive constBits()
        seen.add(bytes(part.constBits()))
        time.sleep(0.12)
    return len(seen) >= frames - 1


def kwin_script(code):
    path = OUT / "script.js"
    path.write_text(code)
    kwin = dbus.SessionBus().get_object("org.kde.KWin", "/Scripting", introspect=False)
    scripting = dbus.Interface(kwin, "org.kde.kwin.Scripting")
    scripting.loadScript(str(path), f"test{time.monotonic_ns()}", signature="ss")
    scripting.start()


def begin(platform="wayland", **config):
    """Source window, peeksable and a fullscreen window over both. Returns the preview's rectangle."""
    configure(**config)
    window = source(platform=platform)
    app = peeksable()
    wait_for(lambda: screenshot().pixel(1300, 900) != 0xFF000000)
    fullscreen()
    wait_for(lambda: screenshot().pixel(960, 1000) == BACKGROUND)
    return settled_rect(), window, app


def overlay():
    rect, _, _ = begin()
    image = screenshot("over-fullscreen")
    check("preview stays above a focused fullscreen window", rect and rect[:3] == (100, 100, 480), rect)
    check("preview shows the source window", shows_source(rect))
    check("preview is live while the source is fully covered", is_live(rect))
    screenshot("over-fullscreen")
    kwin_script('for (const w of workspace.windowList()) if (w.caption.includes("peek source")) w.minimized = true;')
    time.sleep(0.7)
    check("preview is live while the source is minimized", shows_source(rect) and is_live(rect))
    check("source window was never resized", "RESIZED" not in (OUT / "source.log").read_text())
    subprocess.run(["peeksable", "--toggle"], env=ENV)
    check("--toggle hides the preview", bool(wait_for(lambda: preview_rect(screenshot()) is None)))
    subprocess.run(["peeksable", "--toggle"], env=ENV)
    check("--toggle brings it back", visible_at(rect) == rect and shows_source(rect))


def control():
    """Proves that the other checks can fail."""
    source()
    wait_for(lambda: screenshot().pixel(960, 300) != 0xFF000000)
    kwin_script('for (const w of workspace.windowList()) if (w.caption.includes("peek source")) w.keepAbove = true;')
    time.sleep(0.3)
    fullscreen()
    check("an ordinary keep-above window is hidden by fullscreen",
          bool(wait_for(lambda: screenshot("control").pixel(960, 1000) == BACKGROUND)) and preview_rect(screenshot()) is None)
    check("a still picture does not count as live", not is_live((700, 700, 300, 200)))


def drag():
    (x, y, width, height), _, _ = begin()
    grab = (x + 200, y + 150)
    # One process for the whole drag: KWin ignores a release from a device that did not press.
    mover = start("pointer", "fakepointer", *map(str, ("to", *grab, "wait", 100, "down", "by", 800, 400, 400, "wait", 100, "up")))
    path = []
    while mover.poll() is None:
        if rect := preview_rect(screenshot()):
            path.append((rect[0] - x, rect[1] - y))
    check("drag follows the pointer smoothly", len(path) > 4 and path == sorted(path)
          and all(abs(dy - dx / 2) <= 2 for dx, dy in path), path)
    x, y = x + 800, y + 400
    moved = visible_at((x, y, width, height))
    check("drag ends exactly where the pointer does", moved == (x, y, width, height), moved)

    corner = (x + width - 6, y + height - 6)
    pointer("to", *corner, "wait", 100, "down", "by", -180, -120, 40, "up")
    # The shape is fixed, so the pointer cannot be followed both ways: the larger result wins.
    expected = width + max(-180, round(-120 * width / height))
    smaller = visible_at((x, y, expected, round(expected * height / width)), 2)
    check("corner resizes the preview and keeps its shape",
          smaller and abs(smaller[2] - expected) <= 2 and abs(smaller[2] / smaller[3] - width / height) < 0.02, smaller)
    check("resized preview still shows the source", shows_source(smaller))
    check("source window was never resized", "RESIZED" not in (OUT / "source.log").read_text())

    # The controls appear on hover: minimize is the second button from the right.
    pointer("to", smaller[0] + smaller[2] - 38, smaller[1] + 14, "wait", 200)
    screenshot("hover")
    pointer("to", smaller[0] + smaller[2] - 38, smaller[1] + 14, "wait", 60, "down", "wait", 30, "up", "wait", 60)
    small = visible_at((smaller[0], smaller[1], 44, 44))
    check("minimize button shrinks it to an icon", small and small[2:] == (44, 44), small)
    screenshot("minimized")
    pointer("to", small[0] + 22, small[1] + 22, "wait", 100, "down", "wait", 30, "up", "wait", 60)
    restored = visible_at(smaller)
    check("clicking the icon restores it, live", restored == smaller and shows_source(smaller) and is_live(smaller), restored)

    def is_saved():
        p = saved()["previews"][0]
        return (p["x"], p["y"], p["width"], p["height"]) == smaller and not p["minimized"]
    check("using a preview never takes the keyboard focus", " INACTIVE" not in (log := (OUT / "fullscreen.log").read_text()) and " ACTIVE" in log)
    check("position and size are saved", bool(wait_for(is_saved)), saved()["previews"][0])

    # Push far past the corner: a part has to stay on the screen.
    pointer("to", smaller[0] + 100, smaller[1] + 100, "wait", 100, "down", "by", 3000, 3000, 60, "up")
    time.sleep(0.3)
    edge = preview_rect(screenshot("edge"))
    check("a preview cannot be lost off the screen", edge and edge[2] >= 30 and edge[3] >= 30, edge)


def lifecycle():
    rect, first, app = begin()
    check("saved preview returns on start", rect and shows_source(rect), rect)
    first.terminate()
    first.wait()
    check("preview disappears when its window closes", bool(wait_for(lambda: preview_rect(screenshot()) is None)))
    source("another title")
    wait_for(lambda: screenshot().pixel(1300, 900) != BACKGROUND)
    kwin_script('for (const w of workspace.windowList()) if (w.caption.includes("peek fullscreen")) workspace.activeWindow = w;')
    check("and returns when the application opens a new one", visible_at(rect) == rect and shows_source(rect))
    app.terminate()
    app.wait()
    wait_for(lambda: preview_rect(screenshot()) is None)
    app = peeksable()
    check("restarting peeksable restores it", visible_at(rect) == rect and shows_source(rect))
    code = subprocess.run(["peeksable", "--quit"], env=ENV).returncode
    check("--quit ends the running instance", code == 0 and app.wait(5) == 0)


def picker():
    source()
    wait_for(lambda: screenshot().pixel(960, 1000) != 0xFF000000 or screenshot().pixel(700, 300) != 0xFF000000)
    peeksable()
    found = []

    def picker_open():
        kwin_script('for (const w of workspace.windowList()) if (w.caption.includes("Choose Windows"))'
                    ' { w.frameGeometry = {x: 20, y: 20, width: 460, height: 520}; workspace.activeWindow = w; }')
        time.sleep(0.3)
        found[:] = [screenshot("picker")]
        return found[0].pixel(30, 400) not in (0xFF000000,)
    check("first start offers the list of windows", bool(wait_for(picker_open)))
    # Rows start below the title bar and the one-line hint.
    for y in range(90, 150, 12):
        pointer("to", 200, y, "wait", 60, "down", "up", "wait", 250)
        if wait_for(lambda: CONFIG.exists() and saved()["previews"], 2.4):
            break
    previews = saved()["previews"] if CONFIG.exists() else []
    check("clicking a window adds its preview", len(previews) == 1 and previews[0]["appId"] == "peeksable-test-source", previews)
    screenshot("picked")
    if previews:
        p = previews[0]
        check("new preview sits in the bottom right corner, live",
              shows_source((p["x"], p["y"], p["width"], p["height"])) and p["x"] + p["width"] == 1896, "")


def screens():
    begin(x=1300, y=300)
    # With a second screen in the picture, preview_rect() cannot find the preview: look where it should be.
    check("saved preview appears on its screen", shows_source((1300, 300, 480, 331)))
    pointer("to", 1400, 450, "wait", 100, "down", "by", 1000, 0, 100, "up")

    def moved():
        p = saved()["previews"][0]
        return p["screen"] != "Virtual-0" and p
    p = wait_for(moved)
    check("dropping on another screen moves the preview there", bool(p) and (p["x"], p["y"]) == (380, 300), saved()["previews"][0])
    screenshot("second-screen")
    check("it is shown there, live", shows_source((1920 + 380, 300, 480, 331)) and is_live((1920 + 380, 300, 480, 331)))


def x11():
    rect, _, _ = begin(platform="xcb")
    screenshot("x11")
    check("an X11 application can be previewed too", rect and shows_source(rect) and is_live(rect), rect)


try:
    globals()[sys.argv[1]]()
except Exception:
    print("FAIL ", traceback.format_exc(), file=result)
finally:
    for process in processes:
        process.poll() is None and process.kill()
    print("DONE", file=result)
