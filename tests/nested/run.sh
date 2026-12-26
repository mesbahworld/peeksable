#!/bin/bash
# End-to-end tests. Each scenario gets its own headless KWin, D-Bus session and configuration, so
# nothing shows up on, or is changed in, the desktop session this is run from. Scenarios run in parallel.
# Usage: tests/nested/run.sh [scenario[.label]...]    ("drag.1 drag.2" runs the same one twice)
# Results and screenshots: tests/nested/out/<scenario>/
# Needs: kwin_wayland, python3-pyside6, python3-dbus, python3-gobject with at-spi2-core,
# and a build that includes tests/fakeinput.
set -uo pipefail

here=$(cd "$(dirname "$0")" && pwd)
build=${BUILD:-$here/../../build}
[ $# -gt 0 ] || set -- overlay control drag lifecycle splash window order icons organize shortcut screens x11
[ -x "$build/peeksable" ] && [ -x "$build/tests/fakeinput" ] || { echo "Build first: tools/build-in-container.sh"; exit 1; }

run() {
    local out=$here/out/$1 outputs=1 xwayland=
    [ "${1%%.*}" = screens ] && outputs=2
    [ "${1%%.*}" = x11 ] && xwayland=--xwayland
    rm -rf "$out" && mkdir -p "$out/config" "$out/data" "$out/cache"
    # Accessibility goes over the session's own bus, because its usual one is shared with the desktop.
    printf '#!/bin/sh\nexport AT_SPI_BUS_ADDRESS="$DBUS_SESSION_BUS_ADDRESS"\n/usr/libexec/at-spi2-registryd &\nexec python3 -X faulthandler "%s" %s > "$OUT/scenario.log" 2>&1\n' "$here/scenarios.py" "${1%%.*}" > "$out/session"
    chmod +x "$out/session"
    env -u DISPLAY -u WAYLAND_DISPLAY -u XDG_ACTIVATION_TOKEN \
        XDG_CONFIG_HOME="$out/config" XDG_DATA_HOME="$out/data" XDG_CACHE_HOME="$out/cache" \
        PATH="$(cd "$build" && pwd):$(cd "$build" && pwd)/tests:$PATH" OUT="$out" PYTHONDONTWRITEBYTECODE=1 \
        QT_FORCE_STDERR_LOGGING=1 QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1 \
        KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1 KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 \
        timeout 50 dbus-run-session --config-file="$here/dbus.conf" -- kwin_wayland --virtual --width 1920 --height 1080 --output-count $outputs $xwayland \
        --no-lockscreen --socket "peeksable-test-$1-$$" --exit-with-session "$out/session" \
        > "$out/kwin.log" 2>&1
}

for scenario; do
    # Every session is a whole compositor with several applications, so not all of them at once.
    while [ "$(jobs -rp | wc -l)" -ge "${JOBS:-6}" ]; do wait -n; done
    run "$scenario" &
done
wait

status=0
for scenario; do
    echo "== $scenario"
    cat "$here/out/$scenario/result.txt" 2> /dev/null
    tail -n1 "$here/out/$scenario/result.txt" 2> /dev/null | grep -q '^DONE' || { echo "FAIL  did not finish, see out/$scenario"; status=1; }
    grep -q '^FAIL' "$here/out/$scenario/result.txt" 2> /dev/null && status=1
done
exit $status
