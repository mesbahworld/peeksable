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
window rendering while it is covered or minimized, which is what makes the previews useful.

C++ with Qt Quick was chosen over Python with the same QML modules because of permissions. Where KWin
checks which executable asks for window streams, allowing a Python program means allowing
`/usr/bin/python3`, and with it every Python script. Memory use is about the same: the libraries dominate.

## Components

```
TasksModel (KDE) ──windows──▶ PreviewStore ──previews──▶ Preview.qml (one surface each)
                                   │                        ├─ ScreencastingRequest → PipeWireSourceItem
                              previews.json                 └─ DragTracker
Picker.qml ──add/remove──▶ PreviewStore ◀──hide/show── Tray, Remote (D-Bus)
```

| File | Role |
| --- | --- |
| `src/previewstore.*` | The list of previews, matching them to running windows, saving |
| `src/dragtracker.*` | Pointer movement during a drag |
| `src/remote.*` | Single instance, and the `--toggle` and `--quit` commands |
| `src/tray.*` | Tray icon and menu |
| `src/qml/Preview.qml` | A floating preview |
| `src/qml/Picker.qml` | The list of windows; loaded only while open |

## Details worth knowing

**Moving.** KWin does not move layer-shell surfaces interactively, so a preview moves itself by changing
its margins. Normal pointer events are relative to the surface that is moving, and KWin applies margins
asynchronously, so using them makes the window jitter. `DragTracker` uses `zwp_relative_pointer_v1`
instead, which reports movement independent of any surface. It also watches the button on the same event
queue, because Qt delivers presses later than those movements and the start of a fast drag would be lost.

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
in a Wayland session work: KWin treats them like any other window (tested by the `x11` scenario).

## Measurements

One preview, on a laptop with an AMD Radeon Vega and a 144 Hz screen:

| Situation | CPU, of one core |
| --- | --- |
| Hidden | 0 % |
| Window redrawing at 60 fps (headless session) | 7 % |
| Chrome animating at 144 fps under a fullscreen window | 11 % |

Memory is about 105 MB (proportional set size), and about 8 MB more for each further preview.
