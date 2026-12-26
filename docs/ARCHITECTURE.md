# Architecture

## The problem to solve

On Wayland, an application cannot place its own window above others, cannot see other windows, and
cannot position itself. Peeksable needs all three, and "above others" has to include fullscreen windows.

## How KWin stacks windows

KWin sorts windows into layers (`Layer` in `src/effect/globals.h`). From bottom to top, the ones that
matter here:

| Layer | What is in it |
| --- | --- |
| `NormalLayer` | Ordinary windows |
| `AboveLayer` | "Keep above" windows; layer-shell surfaces on the *top* layer |
| `ActiveLayer` | **The focused fullscreen window** |
| `PopupLayer`, notification and OSD layers | Menus, critical notifications, volume display |
| `OverlayLayer` | Layer-shell surfaces on the *overlay* layer |

"Keep above" is therefore not enough: a focused fullscreen window covers it. A layer-shell surface on
the overlay layer is always above. The end-to-end tests check both: `overlay` that a preview stays
visible, and `control` that a keep-above window does not.

## Options considered

| Approach | Above fullscreen | Verdict |
| --- | --- | --- |
| Ordinary window with "keep above" | No | Fails the main requirement |
| Layer-shell, *top* layer | No | Same layer as "keep above"; tested, hidden by fullscreen |
| **Layer-shell, *overlay* layer** | **Yes** | **Chosen** |
| Window rule that forces a layer | Yes, according to user reports; not tested | Changes the user's KWin configuration; the application still cannot restore positions |
| `xx-pip-v1` (picture-in-picture protocol) | Yes, by its layer | Experimental and off unless KWin runs with a special environment variable |
| KWin script or effect | Yes | Runs inside the compositor, where a fault can take the session down |

| Capture | Verdict |
| --- | --- |
| **`zkde_screencast_unstable_v1`** | **Chosen.** Streams one window by its id, without a dialog |
| Desktop portal | Made for screen sharing: asks the user to pick each window in a dialog |
| `org.kde.KWin.ScreenShot2` | Single pictures; polling them is wasteful |

Capture goes through PipeWire as DMA-BUF: KWin renders the window into a GPU buffer and Peeksable
draws that buffer, scaled. A frame is produced only when the window changes. KWin also keeps a streamed
window rendering while it is covered or minimized, which is what makes the previews useful. The exception
is a minimized X11 application: see [X11](#x11).

C++ with Qt Quick was chosen over Python with the same QML modules because of permissions. Where KWin
checks which executable asks for window streams, allowing a Python program means allowing
`/usr/bin/python3`, and with it every Python script. Memory use is about the same: the libraries dominate.

## Components

```
TasksModel (KDE) ──windows──▶ PreviewStore ──previews──▶ Preview.qml (one surface each)
                                   │                        ├─ ScreencastingRequest → PipeWireSourceItem
                              previews.json                 └─ DragTracker
MainWindow.qml ──add/remove/order──▶ PreviewStore ◀──hide/minimize/organize── Tray, Remote, GlobalShortcut
```

| File | Role |
| --- | --- |
| `src/previewstore.*` | The list of previews, front to back: matching them to running windows, saving |
| `src/arranger.*` | Where each preview goes in a layout; geometry only |
| `src/settings.*` | Look of minimized icons, and starting at login |
| `src/desktop.*` | What Plasma and KWin have to be asked for: the area without panels, stacking order |
| `src/globalshortcut.*` | The keyboard shortcut |
| `src/dragtracker.*` | Pointer movement during a drag |
| `src/remote.*` | Single instance, and the commands for a running one, over D-Bus |
| `src/tray.*` | Tray icon and menu |
| `src/qml/Main.qml` | Connects the parts; one `Preview` for each entry in the store |
| `src/qml/Preview.qml` | A floating preview, or its icon while minimized |
| `src/qml/MainWindow.qml` | The window; loaded only while open |
| `src/qml/Splash.qml` | Shown while the window loads, when started by hand; unloaded afterwards |
| `src/qml/Logo.qml` | The logo, with moving parts |
| `data/*.svg` | The same logo as an icon, and in one colour for the system tray |

## Details worth knowing

**Moving.** KWin does not move layer-shell surfaces interactively, so a preview moves itself by changing
its margins. Normal pointer events are relative to the surface that is moving, and KWin applies margins
asynchronously, so using them makes the window jitter. `DragTracker` uses `zwp_relative_pointer_v1`
instead, which reports movement independent of any surface. It also watches the button on the same event
queue, because Qt delivers presses later than those movements and the start of a fast drag would be lost.
It follows the seat rather than Qt's pointer: when a mouse is plugged in or wakes up, older pointer
objects are dead, and a preview can be told it is hovered before there is a new one.

**Resizing from the left.** The surface has to move and grow at once, and KWin applies the two separately,
so the right edge would tremble. During that drag the surface is anchored to the right edge of the screen
instead of the left, and only its width changes.

**Order.** All previews are on the same layer, and Wayland gives an application no way to order them.
KWin's scripting interface can: a short script, loaded over D-Bus and unloaded again, raises the
surfaces from back to front. They are recognized by process id and position. This happens when a
preview appears, is put somewhere else or changes its position in the order. If scripting is not available,
the most recently shown preview is in front.

**Free area.** Layouts avoid panels. Qt reports the full screen on Wayland, so the area comes from Plasma
(`org.kde.PlasmaShell.StrutManager`), with the full screen as the fallback.

**Shortcut.** `KGlobalAccel` hands out a key only once. The first of three that is free is taken, and a
choice made in System Settings always wins.

**Screens.** A layer-shell surface belongs to one screen. Dropping a preview on another screen maps it
again there. `Window.screen` cannot be used for the calculations, as Qt changes it as soon as the surface
overlaps another screen.

**Matching windows.** Window ids do not survive a restart of the application. A preview stores the
application id and the last title, and picks the window of that application with the most similar title.
When a window closes while Peeksable runs, its preview only accepts windows opened *afterwards*, so it
never jumps to another window of the same application that happened to be open.

**Timing.** KWin announces a window shortly before it is mapped and refuses to stream it until then. The
store waits for the `IsMapped` role.

**Cost.** Hiding or minimizing a preview ends its stream instead of only hiding the picture.

**No compiled QML.** Qt can compile QML to C++, but that code uses private parts of Qt and stops working
with the next Qt release. An RPM containing it would hold back the system's Qt updates. The QML is loaded
as source instead (`NO_CACHEGEN`); Qt caches it on the first start.

## Permissions

KWin 6.8 offers `zkde_screencast_unstable_v1` and `org_kde_plasma_window_management` to every application
that is not sandboxed. Other versions may require the `X-KDE-Wayland-Interfaces` entry in the installed
`.desktop` file, which has to name the executable that is running. In that case Peeksable works only once
installed, not from the build directory. A Flatpak could not use these interfaces.

Both interfaces are private to KDE and can change between Plasma versions. Peeksable uses them only
through KDE's own QML modules, which are updated together with Plasma.

## X11

An X11 session is not supported. Both the overlay layer and the window streams are Wayland protocols
of KWin, so X11 would need a second implementation of the display and capture parts. X11 *applications*
in a Wayland session work: KWin treats them like any other window (tested by the `x11` scenario). The one
difference: while an X11 application is minimized it produces no new pictures, so its preview stands
still until the window is restored.

## Measurements

One preview unless noted, on a laptop with an AMD Radeon Vega and a 144 Hz screen:

| Situation | CPU, of one core |
| --- | --- |
| Hidden | 0 % |
| Window redrawing at 60 fps (headless session) | 7 % |
| Three such windows, three previews | 25 % |
| Chrome animating at 144 fps under a fullscreen window | 11 % |

Memory (proportional set size) is about 110 MB with one preview and 140 to 170 MB with three. It differs by
about 20 MB from run to run, so compare several.
