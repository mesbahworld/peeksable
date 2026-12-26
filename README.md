<p align="center"><img src="data/io.github.mesbahworld.peeksable.svg" width="128" alt=""></p>

<h1 align="center">Peeksable</h1>

<p align="center">Keep an eye on every window. A lightweight floating application viewer for Linux.</p>

Peeksable shows small live previews of running windows that stay on top of everything, **including
fullscreen applications**. Watch what a browser, a test run or a build is doing while you keep
working in another window.

- **Live:** the preview follows the window in real time, even when that window is covered or minimized
  (a minimized X11 application is [an exception](#limits)).
- **Always visible:** previews stay above focused fullscreen windows.
- **Out of the way:** using a preview never takes the keyboard focus, and never resizes or touches the
  original window.
- **Several at once:** move, resize and minimize each one, or arrange them all with one click.
- **Remembers:** previews return in the same place, with the same applications, after a restart.
- **Light:** no video encoding and no copying through the CPU. Hidden previews use no CPU at all.

## Requirements

KDE Plasma 6 on Wayland. Developed and tested on Fedora 45 with Plasma 6.8. X11 applications can be
previewed as well, but an X11 session is not supported: see
[the architecture notes](docs/ARCHITECTURE.md#x11).

At run time it uses the QML modules of `layer-shell-qt`, `kpipewire`, `plasma-workspace`, `kf6-kirigami`
and `kf6-qqc2-desktop-style`. All of them are part of a standard Plasma desktop.

## Install

```sh
git clone https://github.com/mesbahworld/peeksable.git
cd peeksable
./install.sh
```

This builds Peeksable, installs it for your user under `~/.local`, and starts it. It needs no root. If the
development packages are missing, it builds in a [Podman](https://podman.io) container, which downloads
about 1 GB the first time. Run it again to update, or remove Peeksable with `./install.sh --uninstall`.

**As a package**, for all users of the computer:

```sh
tools/build-rpm.sh
sudo dnf install ./dist/peeksable-*.rpm
```

The package fits only the Fedora release it was built on. Use one way or the other, not both.

## Use

Start **Peeksable** from the application menu. In its window, click an open window to add a preview of it.

### Previews

| To | Do this |
| --- | --- |
| Move a preview | Drag it anywhere |
| Resize it | Drag one of its bottom corners; it keeps the shape of the window |
| Minimize it to an icon | Point at it and click the arrow |
| **Restore it** | **Click the icon**; the preview returns to where it was |
| Move the icon | Drag it; it keeps its own place |
| Remove a preview | Point at it and click the cross |

### All previews at once

| To | Do this |
| --- | --- |
| Hide or show them | Press <kbd>Meta</kbd>+<kbd>Shift</kbd>+<kbd>P</kbd>, or middle-click the tray icon |
| Minimize or restore them | *Minimize All* and *Restore All*, in the window or the tray menu |
| Arrange them | *Organize*, in the window or the tray menu: along an edge, in a grid, or in a stack |
| Choose which one is in front | Drag the handles in the window's list; the first one is in front |

*Organize* arranges previews and minimized icons separately, on the screen they are on.

### Window, tray and quitting

Closing the window keeps the previews. **Click the tray icon** to open the window again. To end Peeksable,
use *Quit* in the window or the tray menu.

### Settings

The *Settings* tab has the opacity and glow of minimized icons, *Start at login*, and the keyboard
shortcut. If another application already uses Meta+Shift+P, Peeksable takes Meta+Ctrl+P or Meta+Shift+V;
the tab shows the one in use.

### Commands

| Command | Result |
| --- | --- |
| `peeksable` | Opens the window |
| `peeksable --background` | Starts with only the previews and the tray icon |
| `peeksable --toggle` | Hides or shows the previews |
| `peeksable --organize right` | Arranges them: `left`, `right`, `top`, `bottom`, `grid` or `stack` |
| `peeksable --quit` | Quits |

### When a window closes

When a previewed window closes, its preview disappears and waits. The next window the same application
opens takes its place, so a browser that is restarted for every test run stays in view.

Everything is stored in `~/.config/peeksable`. The list of previews contains window titles and is readable
only by you.

## Limits

- The preview of an X11 application, such as VLC, stands still while that application is minimized. It
  continues when the window is restored. Covered windows, and Wayland applications, are always live.
- Previews are pictures: they do not pass clicks or keys to the application.
- After a restart, a preview is matched by application and window title. If an application has several
  windows with similar titles, it may pick the wrong one; choose the right one from the list.
- Previews can be moved with a mouse or touchpad, not by touch.

## Development

[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) explains how it works and why it is built this way.

```sh
tools/build-in-container.sh   # build and unit tests, without installing development packages
tests/nested/run.sh           # end-to-end tests, about 30 seconds
tests/nested/measure.sh 1     # CPU and memory use with one preview
```

To build directly on Fedora:

```sh
sudo dnf install gcc-c++ cmake qt6-qtbase-devel qt6-qtdeclarative-devel kf6-kglobalaccel-devel \
    wayland-devel wayland-protocols-devel
cmake -B build-native && cmake --build build-native && ctest --test-dir build-native
```

The end-to-end tests run in headless KWin sessions of their own and do not touch your desktop. They
need `python3-pyside6`, `python3-dbus` and `python3-gobject`.

## Contributing

Bug reports, ideas and pull requests are welcome. For a larger change, please open an issue first. Run
the unit tests and the end-to-end tests before you send a pull request. By sending one, you agree that
your contribution is published under the license below.

## License

[PolyForm Noncommercial 1.0.0](LICENSE.md). In short: you may read, use, change, fork and share Peeksable
for free, for any noncommercial purpose. You may not sell it, or use it commercially. The license
itself is what counts, not this summary.
