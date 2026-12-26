#!/bin/bash
# Installs a finished build for the current user, under ~/.local. No root needed.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
prefix=${PREFIX:-$HOME/.local}
id=io.github.mesbahworld.peeksable

install -Dm755 "$root/build/peeksable" "$prefix/bin/peeksable"
install -Dm644 "$root/data/$id.svg" "$prefix/share/icons/hicolor/scalable/apps/$id.svg"
# Absolute paths, because the desktop session does not always have ~/.local/bin in its PATH.
install -d "$prefix/share/applications"
sed "s|^Exec=peeksable|Exec=$prefix/bin/peeksable|" "$root/data/$id.desktop" > "$prefix/share/applications/$id.desktop"
command -v kbuildsycoca6 > /dev/null && kbuildsycoca6 2> /dev/null || true
echo "Installed $prefix/bin/peeksable"
