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
import gi
from PySide6.QtGui import QColor, QImage

gi.require_version("Atspi", "2.0")
from gi.repository import Atspi, GLib  # noqa: E402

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


def source(title="peek source", colour="#00ff00", platform="wayland"):
    return start("source", "env", f"QT_QPA_PLATFORM={platform}", "python3", HERE / "fixture.py", "source", title, colour)


def fullscreen():
    return start("fullscreen", "python3", HERE / "fixture.py", "fullscreen")


def pointer(*commands):
    return subprocess.run(["fakeinput", *map(str, commands)], env=ENV, check=True)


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


def configure(*previews):
    """Saved state with one preview for each given set of changes to the defaults."""
    CONFIG.parent.mkdir(parents=True, exist_ok=True)
    default = {"id": "one", "appId": "peeksable-test-source", "appName": "Source", "title": "peek source",
               "screen": "Virtual-0", "x": 100, "y": 100, "width": 480, "height": 320, "minimized": False}
    CONFIG.write_text(json.dumps({"version": 1, "hidden": False, "previews": [default | changes for changes in previews]}))


def peeksable(*options):
    return start("peeksable", "peeksable", *(options or ["--background"]))


def widget(name, role=None, timeout=5.0):
    """Finds a visible control of the main window by its accessible name."""
    def search(node):
        for i in range(node.get_child_count()):
            child = node.get_child_at_index(i)
            if not child:
                continue
            if child.get_name() == name and (not role or child.get_role_name() == role) \
                    and child.get_state_set().contains(Atspi.StateType.SHOWING):
                return child
            if found := search(child):
                return found
        return None

    def find():
        try:
            return search(Atspi.get_desktop(0))
        except GLib.Error:  # it changed while being read
            return None
    found = wait_for(find, timeout)
    if not found and timeout > 1:
        raise RuntimeError(f"no control called {name!r}")
    return found


def client_area(caption="Previews"):
    """Position and size of a window without its frame."""
    tag = f"T{time.monotonic_ns()}"
    kwin_script(f'''for (const w of workspace.windowList()) if (w.caption.startsWith("{caption}")) {{
        const g = w.clientGeometry; console.warn("{tag}", g.x, g.y, g.width, g.height, "end"); }}''')
    line = wait_for(lambda: next((line for line in (OUT / "kwin.log").read_text().splitlines() if tag in line), None))
    return [round(float(number)) for number in line.split(tag)[1].split()[:4]]


def center(control):
    x, y, _, _ = client_area()
    extents = control.get_extents(Atspi.CoordType.WINDOW)
    return x + extents.x + extents.width // 2, y + extents.y + extents.height // 2


def press(name, role=None):
    """Clicks a control of the main window with the mouse."""
    for _ in range(5):
        try:
            place = center(widget(name, role))
        except GLib.Error:  # replaced since it was found
            time.sleep(0.2)
            continue
        pointer("to", *place, "wait", 80, "down", "wait", 30, "up", "wait", 80)
        return
    raise RuntimeError(f"cannot press {name!r}")


def main_window():
    """Whether the main window is open, and whether it is the active one."""
    tag = f"T{time.monotonic_ns()}"
    kwin_script(f'''const w = workspace.windowList().filter(w => w.caption.startsWith("Previews"));
        console.warn("{tag}", w.length, w.length > 0 && w[0].active, "end");''')
    line = wait_for(lambda: next((line for line in (OUT / "kwin.log").read_text().splitlines() if tag in line), None))
    count, active = line.split(tag)[1].split()[:2]
    return int(count), active == "true"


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


def begin(platform="wayland", **preview):
    """Source window, peeksable and a fullscreen window over both. Returns the preview's rectangle."""
    configure(preview)
    window = source(platform=platform)
    app = peeksable()
    wait_for(lambda: screenshot().pixel(1300, 900) != 0xFF000000)
    fullscreen()
    wait_for(lambda: screenshot().pixel(960, 1000) == BACKGROUND)
    rect = settled_rect()
    if not rect:
        raise RuntimeError("the preview did not appear")
    return rect, window, app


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
    mover = start("pointer", "fakeinput", *map(str, ("to", *grab, "wait", 100, "down", "by", 800, 400, 400, "wait", 100, "up")))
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

    # The left corner: the right edge must not move, not even in between.
    right = smaller[0] + smaller[2]
    mover = start("pointer", "fakeinput", *map(str, ("to", smaller[0] + 6, smaller[1] + smaller[3] - 6, "wait", 100,
                                                     "down", "by", -150, 0, 150, "wait", 100, "up")))
    edges = set()
    while mover.poll() is None:
        if rect := preview_rect(screenshot()):
            edges.add(rect[0] + rect[2])
    smaller = visible_at((right - smaller[2] - 150, smaller[1], smaller[2] + 150, round((smaller[2] + 150) * height / width)), 2)
    check("left corner resizes too, with the right edge fixed",
          edges == {right} and smaller[0] + smaller[2] == right and smaller[2] == expected + 150, (edges, smaller))

    # The controls appear on hover: minimize is the second button from the right.
    pointer("to", smaller[0] + smaller[2] - 38, smaller[1] + 14, "wait", 200)
    screenshot("hover")
    pointer("to", smaller[0] + smaller[2] - 38, smaller[1] + 14, "wait", 60, "down", "wait", 30, "up", "wait", 60)
    small = wait_for(lambda: (rect := preview_rect(screenshot())) and rect[2] < 90 and rect)
    check("minimize button shrinks it to an icon", bool(small), small)
    screenshot("minimized")
    # A hand is never quite still: move a little while clicking.
    pointer("to", smaller[0] + 20, smaller[1] + 20, "wait", 100, "down", "by", 5, 3, 3, "wait", 30, "up", "wait", 60)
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


def window():
    source()
    app = peeksable("--toggle")  # not running yet: starts in the background
    time.sleep(1)
    check("it can start without a window", main_window()[0] == 0)
    subprocess.run(["peeksable"], env=ENV)
    check("starting it again opens the main window", bool(wait_for(lambda: main_window() == (1, True))))
    screenshot("empty")
    press("Add a preview of peek source")
    check("clicking a window adds its preview", bool(wait_for(lambda: CONFIG.exists() and saved()["previews"])))
    p = saved()["previews"][0]
    check("a new preview sits in the bottom right corner, live",
          p["x"] + p["width"] == 1904 and shows_source((p["x"], p["y"], p["width"], p["height"])), p)
    screenshot("window")
    kwin_script('for (const w of workspace.windowList()) if (w.caption.startsWith("Previews")) w.closeWindow();')
    check("closing the window leaves the preview", bool(wait_for(lambda: main_window()[0] == 0))
          and app.poll() is None and shows_source((p["x"], p["y"], p["width"], p["height"])))
    subprocess.run(["peeksable"], env=ENV)
    check("the closed window comes back", bool(wait_for(lambda: main_window() == (1, True))))
    kwin_script('for (const w of workspace.windowList()) if (w.caption.includes("peek source")) workspace.activeWindow = w;')
    wait_for(lambda: main_window() == (1, False))
    subprocess.run(["peeksable"], env=ENV)
    check("a window behind others comes to the front", bool(wait_for(lambda: main_window() == (1, True))))

    press("Settings")
    widget("Start at login")
    time.sleep(0.3)
    screenshot("settings")
    entry = OUT / "config/autostart/io.github.mesbahworld.peeksable.desktop"
    press("Start at login")
    check("start at login adds an autostart entry", bool(wait_for(entry.exists)) and "--background" in entry.read_text())
    press("Start at login")
    check("and removes it again", bool(wait_for(lambda: not entry.exists())))
    press("Quit")
    check("the Quit button ends the application", app.wait(5) == 0)


def splash():
    def state(app):
        """Number of splash screens, which have no title, of main windows, and the title of the active window."""
        tag = f"T{time.monotonic_ns()}"
        kwin_script(f'''const own = workspace.windowList().filter(w => w.pid == {app.pid});
            console.warn("{tag}", own.filter(w => w.caption == "").length, own.filter(w => w.caption.startsWith("Previews")).length,
                         workspace.activeWindow ? workspace.activeWindow.caption : "", "end");''')
        line = wait_for(lambda: next((line for line in (OUT / "kwin.log").read_text().splitlines() if tag in line), None))
        splashes, windows, title = line.split(tag)[1].rsplit("end", 1)[0].strip().split(" ", 2)
        return int(splashes), int(windows), title.strip('" ')

    source()
    wait_for(lambda: screenshot().pixel(960, 540) != 0xFF000000)
    time.sleep(0.5)
    app, began = start("peeksable", "peeksable"), time.monotonic()
    first = wait_for(lambda: (now := state(app))[0] and now)
    check("a splash screen greets before the window, without taking the focus",
          first and first[:2] == (1, 0) and first[2].startswith("peek source"), first)
    for i in range(9):
        screenshot(f"splash{i}")
        time.sleep(0.12)
    last = wait_for(lambda: (now := state(app))[:2] == (0, 1) and now)
    took = time.monotonic() - began
    check("then the main window opens and is active", last and last[2].startswith("Previews"), last or state(app))
    check("all that within three seconds", took < 3, took)
    subprocess.run(["peeksable", "--quit"], env=ENV)
    app.wait(5)

    app = start("peeksable", "peeksable")
    shown = wait_for(lambda: state(app)[0])
    pointer("to", 960, 540, "wait", 60, "down", "wait", 30, "up")
    clicked = time.monotonic()
    opened = wait_for(lambda: state(app)[1])
    check("a click skips it", shown and opened and time.monotonic() - clicked < 0.6, time.monotonic() - clicked)
    subprocess.run(["peeksable", "--quit"], env=ENV)
    app.wait(5)

    app = peeksable("--background")
    seen = [state(app)[:2] for _ in range(12) if not time.sleep(0.15)]
    check("starting in the background shows neither", set(seen) == {(0, 0)} and app.poll() is None, seen)


def order():
    yellow, cyan = 0xFFFFFF00, 0xFF00FFFF
    configure({"id": "one", "title": "peek one"}, {"id": "two", "title": "peek two", "x": 200, "y": 150})
    source("peek one", "#ffff00")
    source("peek two", "#00ffff")
    peeksable("--background")

    def front():  # both previews cover this place with their left half
        return screenshot().pixel(300, 210)
    check("the first preview is in front", bool(wait_for(lambda: front() == yellow)), hex(front()))
    time.sleep(0.6)
    check("and stays there", front() == yellow, hex(front()))
    pointer("to", 560, 440, "wait", 100, "down", "wait", 30, "up", "wait", 400)
    check("clicking the one behind does not change that", front() == yellow, hex(front()))

    subprocess.run(["peeksable"], env=ENV)
    wait_for(lambda: main_window() == (1, True))
    kwin_script('for (const w of workspace.windowList()) if (w.caption.startsWith("Previews")) w.frameGeometry = {x: 1000, y: 100, width: 520, height: 700};')
    time.sleep(0.6)
    screenshot("order-before")
    handles = []

    def collect(node):
        for i in range(node.get_child_count()):
            child = node.get_child_at_index(i)
            if child.get_name() == "Change order" and child.get_state_set().contains(Atspi.StateType.SHOWING):
                handles.append(child)
            collect(child)
    collect(Atspi.get_desktop(0))
    first, second = sorted((center(handle) for handle in handles), key=lambda place: place[1])
    pointer("to", *second, "wait", 200, "down", "by", 0, first[1] - second[1] - 12, 40, "wait", 150, "up")
    check("dragging a row to the top puts its preview in front", bool(wait_for(lambda: front() == cyan)), (hex(front()), first, second))
    screenshot("order-after")
    check("the order is saved", bool(wait_for(lambda: [p["id"] for p in saved()["previews"]] == ["two", "one"])))


def icons():
    ini = OUT / "config/peeksable/settings.ini"
    (rect, _, _) = begin(x=600, y=400, minimized=True)
    check("an icon has a glow around it", rect and rect[0] < 600 and rect[2] > 60, rect)
    time.sleep(2)  # the pulse
    image = screenshot("glow")
    body = image.pixel(606, 420)
    around = QColor(image.pixel(624, 394))
    check("the glow is clearly brighter than what is behind it", around.lightness() > QColor(BACKGROUND).lightness() + 25, around.name())
    subprocess.run(["peeksable"], env=ENV)
    press("Settings")
    press("Glow")
    # The main window is in the middle of the screen, so look at the setting and, below, at the icon without it.
    check("the glow can be switched off", bool(wait_for(lambda: ini.exists() and "Glow=false" in ini.read_text())))
    widget("Opacity", "slider").get_value_iface().set_current_value(0.4)
    kwin_script('for (const w of workspace.windowList()) if (w.caption.startsWith("Previews")) w.closeWindow();')
    wait_for(lambda: main_window()[0] == 0)
    plain = settled_rect()
    check("without glow only the icon is left", plain == (600, 400, 48, 48), plain)
    pixel = QColor(screenshot("plain").pixel(606, 420))
    check("opacity applies to the icon", pixel != QColor(body) and pixel.blue() > QColor(body).blue(), (QColor(body).name(), pixel.name()))
    pointer("to", 624, 424, "wait", 300)
    check("the icon is solid under the pointer", QColor(screenshot("icon-hover").pixel(603, 424)).blue() < pixel.blue())
    pointer("to", 620, 420, "wait", 60, "down", "by", 300, 100, 50, "up", "wait", 200)
    check("an icon can be moved", preview_rect(screenshot()) == (900, 500, 48, 48), preview_rect(screenshot()))
    pointer("to", 924, 524, "wait", 60, "down", "wait", 30, "up")
    back = visible_at((600, 400, 480, 331))
    check("clicking it opens the preview where it was before", back == (600, 400, 480, 331) and shows_source(back), back)


def organize():
    names = ["a", "b", "c"]
    configure(*({"id": n, "title": f"peek {n}", "x": 100 + 90 * i, "y": 100 + 60 * i} for i, n in enumerate(names)))
    for name in names:
        source(f"peek {name}")
    peeksable()
    time.sleep(1.5)
    fullscreen()
    wait_for(lambda: screenshot().pixel(960, 1070) == BACKGROUND)
    rect = settled_rect()

    def placed():
        return [(p["x"], p["y"], p["width"], p["height"]) for p in saved()["previews"]]
    before = placed()
    outlines = {"right": lambda r: r[0] + r[2] == 1904, "left": lambda r: r[0] == 16,
                "bottom": lambda r: r[1] + r[3] == 1064, "top": lambda r: r[1] == 16,
                "grid": lambda r: r[0] < 400 and r[1] < 200 and r[3] > 800, "stack": lambda r: r[0] + r[2] == 1904 and r[1] + r[3] == 1064}
    for layout, matches in outlines.items():
        subprocess.run(["peeksable", "--organize", layout], env=ENV)
        rect = wait_for(lambda: (r := preview_rect(screenshot())) and matches(r) and r)
        check(f"organize: {layout}", bool(rect), rect or preview_rect(screenshot()))
        screenshot(f"organize-{layout}")
    subprocess.run(["peeksable"], env=ENV)
    press("Minimize All")
    check("Minimize All", bool(wait_for(lambda: all(p["minimized"] for p in saved()["previews"]))))
    press("Bottom Edge")
    icons = wait_for(lambda: (p := saved()["previews"]) and all(q.get("iconY") == 1080 - 64 for q in p) and [q["iconX"] for q in p])
    check("icons are organized as well", icons == [16, 80, 144], icons)
    press("Restore All")
    check("Restore All", bool(wait_for(lambda: not any(p["minimized"] for p in saved()["previews"]))))


def shortcut():
    # Something else already has the first choice.
    taken = dbus.Interface(dbus.SessionBus().get_object("org.kde.kglobalaccel", "/kglobalaccel"), "org.kde.KGlobalAccel")
    action = ["other", "thing", "Other", "Thing"]
    meta, shift, ctrl, key_p = 0x10000000, 0x02000000, 0x04000000, 0x50
    keys = dbus.Array([dbus.Struct([dbus.Array([meta | shift | key_p, 0, 0, 0], signature="i")], signature=None)], signature="(ai)")
    taken.doRegister(action)
    taken.setShortcutKeys(action, keys, dbus.UInt32(2), signature="asa(ai)u")
    (rect, _, app) = begin()
    left_ctrl, left_shift, left_meta, p = 29, 42, 125, 25

    def hit(modifier):
        pointer("press", left_meta, "press", modifier, "press", p, "wait", 30, "release", p, "release", modifier, "release", left_meta)
    hit(left_shift)
    time.sleep(0.6)
    check("a shortcut that is in use elsewhere is left alone", preview_rect(screenshot()) == rect)
    hit(left_ctrl)
    check("the next free one hides the previews, over fullscreen", bool(wait_for(lambda: preview_rect(screenshot()) is None)))
    hit(left_ctrl)
    check("and shows them again", visible_at(rect) == rect)
    subprocess.run(["peeksable"], env=ENV)
    press("Settings")
    check("the settings show which one it is", bool(widget("Meta+Ctrl+P") or widget("Ctrl+Meta+P")))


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
    # Known limit, see the README. If this fails because the preview is live, the limit is gone.
    kwin_script('for (const w of workspace.windowList()) if (w.caption.includes("peek source")) w.minimized = true;')
    time.sleep(0.7)
    check("it stands still while minimized", shows_source(rect) and not is_live(rect))
    kwin_script('for (const w of workspace.windowList()) if (w.caption.includes("peek source")) w.minimized = false;')
    time.sleep(0.7)
    check("and continues when restored", is_live(rect))


try:
    globals()[sys.argv[1]]()
except Exception:
    print("FAIL ", traceback.format_exc(), file=result)
finally:
    for process in processes:
        process.poll() is None and process.kill()
    print("DONE", file=result)
