# Peeksable

A lightweight floating application viewer for Linux.

Peeksable shows small live previews of running windows that stay on top of everything, **including
fullscreen applications**. Watch what a browser, a test run or a build is doing while you keep
working in another window.

- **Live:** the preview follows the window in real time, even when that window is covered or minimized.
- **Always visible:** previews stay above focused fullscreen windows.
- **Out of the way:** using a preview never takes the keyboard focus, and never resizes or touches the
  original window.
- **Several at once:** each preview can be moved, resized and minimized on its own.
- **Remembers:** previews return in the same place, with the same applications, after a restart.
- **Light:** no video encoding and no copying through the CPU. Hidden previews use no CPU at all.

## Requirements

KDE Plasma 6 on Wayland. Developed and tested on Fedora 45 with Plasma 6.8. X11 applications can be
previewed as well, but an X11 session is not supported: see
[the architecture notes](docs/ARCHITECTURE.md#x11).

## Install

With the development packages (needs root once):

```sh
sudo dnf install gcc-c++ cmake qt6-qtbase-devel qt6-qtdeclarative-devel wayland-devel wayland-protocols-devel
cmake -B build && cmake --build build
```

Or, without installing anything on the system, in a Podman container:

```sh
tools/build-in-container.sh
```

Then install it for your user, under `~/.local`:

```sh
tools/install-user.sh
```

At run time Peeksable uses the QML modules of `layer-shell-qt`, `kpipewire`, `plasma-workspace` and
`kf6-kirigami`. All of them are part of a standard Plasma desktop.

## Use

Start **Peeksable** from the application menu, or run `peeksable`. The first start opens the list of
windows: click one to add its preview, and click it again to remove it.

| To | Do this |
| --- | --- |
| Move a preview | Drag it anywhere |
| Resize it | Drag its bottom right corner; it keeps the shape of the window |
| Minimize it to an icon | Point at it and click the arrow; click the icon to restore it |
| Remove it | Point at it and click the cross |
| Hide or show all previews | Click the tray icon, or run `peeksable --toggle` |
| Choose windows | Tray menu → *Choose Windows…*, or run `peeksable` again |
| Quit | Tray menu → *Quit*, or run `peeksable --quit` |

**Keyboard shortcut:** in System Settings → Keyboard → Shortcuts, add the application *Peeksable* and
assign a key to *Show or Hide Previews*.

**Start with the desktop:** add *Peeksable* in System Settings → Autostart.

When a previewed window closes, its preview disappears and waits. The next window the same application
opens takes its place, so a browser that is restarted for every test run stays in view. The list of
windows shows waiting previews at the bottom, where they can be removed.

Settings are stored in `~/.config/peeksable/previews.json`. The file contains window titles and is
readable only by you.

## Limits

- Previews are pictures: they do not pass clicks or keys to the application.
- After a restart, a preview is matched by application and window title. If an application has several
  windows with similar titles, it may pick the wrong one; choose the right one from the list.
- Previews can be moved with a mouse or touchpad, not by touch.

## Development

[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) explains how it works and why it is built this way.

```sh
ctest --test-dir build        # unit tests
tests/nested/run.sh           # end-to-end tests, about 20 seconds
tests/nested/measure.sh 1     # CPU and memory use with one preview
```

The end-to-end tests run in headless KWin sessions of their own and do not touch your desktop. They
need `python3-pyside6` and `python3-dbus`.
