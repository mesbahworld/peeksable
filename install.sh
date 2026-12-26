#!/bin/bash
# Installs Peeksable for the current user, under ~/.local. No root needed.
#
#   ./install.sh               build, install or update, and start it
#   ./install.sh --no-start    the same, but leave a running Peeksable alone and do not start it
#   ./install.sh --uninstall   remove it (previews and settings are kept)
set -euo pipefail
cd "$(dirname "$0")"

id=io.github.mesbahworld.peeksable
prefix=${PREFIX:-$HOME/.local}
config=${XDG_CONFIG_HOME:-$HOME/.config}
program=$prefix/bin/peeksable
entry=$prefix/share/applications/$id.desktop
icons=$prefix/share/icons/hicolor/scalable/apps

refresh_menu() {
    if command -v kbuildsycoca6 > /dev/null; then kbuildsycoca6 2> /dev/null || true; fi
    # Without this, a running Plasma may not find new icons, and leaves a gap in the system tray.
    if command -v dbus-send > /dev/null; then
        dbus-send --session --type=signal /KIconLoader org.kde.KIconLoader.iconChanged int32:0 2> /dev/null || true
    fi
}

case ${1:-} in
--uninstall)
    [ ! -x "$program" ] || "$program" --quit 2> /dev/null || true
    rm -fv "$program" "$entry" "$icons/$id.svg" "$icons/$id-symbolic.svg" "$config/autostart/$id.desktop"
    refresh_menu
    echo "Peeksable is removed. Your previews and settings are still in $config/peeksable"
    exit ;;
"" | --no-start) ;;
*)
    sed -n '2,7s/^# \{0,1\}//p' "$0"
    exit 2 ;;
esac

build=build
if type cmake g++ wayland-scanner > /dev/null 2>&1 &&
    cmake -S . -B build-native -DBUILD_TESTING=OFF > build.log 2>&1; then
    echo "Building..."
    build=build-native
    cmake --build $build --parallel >> build.log 2>&1 || { tail -30 build.log; exit 1; }
elif command -v podman > /dev/null; then
    echo "Building in a container, because the development packages are not installed."
    echo "The first time, this downloads about 1 GB and takes a few minutes..."
    tools/build-in-container.sh > build.log 2>&1 || { tail -30 build.log; exit 1; }
else
    cat << EOF
The packages needed to build Peeksable are missing. Install them, then run this again:

  sudo dnf install gcc-c++ cmake qt6-qtbase-devel qt6-qtdeclarative-devel \\
      kf6-kglobalaccel-devel wayland-devel wayland-protocols-devel
EOF
    exit 1
fi

[ "${1:-}" = --no-start ] || [ ! -x "$program" ] || "$program" --quit 2> /dev/null || true
install -Dm755 $build/peeksable "$program"
install -Dm644 -t "$icons" "data/$id.svg" "data/$id-symbolic.svg"
# Absolute paths, because the desktop session does not always have ~/.local/bin in its PATH.
install -d "$(dirname "$entry")"
sed "s|^Exec=peeksable|Exec=$program|" "data/$id.desktop" > "$entry"
refresh_menu
echo "Installed $program"

if [ "${1:-}" != --no-start ]; then
    if command -v kstart > /dev/null; then
        kstart --application "$id" > /dev/null 2>&1
    else
        setsid -f "$program" > /dev/null 2>&1
    fi
    echo "Peeksable is running. Look for its icon in the system tray."
fi
