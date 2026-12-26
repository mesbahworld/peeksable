#!/bin/bash
# Measures peeksable's CPU and memory use in a headless KWin with 1200x800 sources redrawing at 60 fps.
# Usage: tests/nested/measure.sh [number of previews]     Takes about 20 seconds.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd); build=${BUILD:-$here/../../build}; count=${1:-1}
if [ -z "${MEASURE_INSIDE:-}" ]; then
    out=$here/out/measure-$count; rm -rf "$out"; mkdir -p "$out/config/peeksable" "$out/data" "$out/cache"
    env -u DISPLAY -u WAYLAND_DISPLAY -u XDG_ACTIVATION_TOKEN MEASURE_INSIDE=1 OUT="$out" COUNT="$count" BUILD="$build" \
        XDG_CONFIG_HOME="$out/config" XDG_DATA_HOME="$out/data" XDG_CACHE_HOME="$out/cache" PYTHONDONTWRITEBYTECODE=1 \
        KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 timeout 50 dbus-run-session --config-file="$here/dbus.conf" -- kwin_wayland --virtual --width 1920 --height 1080 \
        --no-lockscreen --socket "peeksable-measure-$count-$$" --exit-with-session "$0" > "$out/kwin.log" 2>&1
    cat "$out/result.txt"; exit
fi
export QT_QPA_PLATFORM=wayland QT_FORCE_STDERR_LOGGING=1
previews=
for i in $(seq "$COUNT"); do
    sed 's/interval: 50/interval: 16/' "$here/fixture.py" > "$OUT/fixture$i.py"
    sed -i "s/peeksable-test-/peeksable-test-$i-/" "$OUT/fixture$i.py"
    python3 "$OUT/fixture$i.py" source > /dev/null 2>&1 &
    previews+="${previews:+,}{\"id\":\"$i\",\"appId\":\"peeksable-test-$i-source\",\"title\":\"peek source\",\"screen\":\"Virtual-0\",\"x\":$((i * 500 - 480)),\"y\":20,\"width\":480,\"height\":331}"
done
echo "{\"version\":1,\"hidden\":false,\"previews\":[$previews]}" > "$XDG_CONFIG_HOME/peeksable/previews.json"
"$BUILD/peeksable" --background > "$OUT/peeksable.log" 2>&1 & app=$!
ticks() { awk '{print $14 + $15}' "/proc/$1/stat"; }
sample() { # label
    local kwin before after kbefore kafter
    kwin=$(ps -o ppid= -p $$ | tr -d ' ')
    before=$(ticks $app); kbefore=$(ticks "$kwin"); sleep 5; after=$(ticks $app); kafter=$(ticks "$kwin")
    awk -v l="$1" -v a=$((after - before)) -v k=$((kafter - kbefore)) -v p="$(awk '/^Pss:/{print $2}' /proc/$app/smaps_rollup)" \
        -v r="$(awk '/^VmRSS/{print $2}' /proc/$app/status)" \
        'BEGIN {printf "%-24s peeksable %4.1f%% of one core   kwin %4.1f%%   memory %d MB proportional, %d MB resident\n", l, a/5, k/5, p/1024, r/1024}' >> "$OUT/result.txt"
}
sleep 4; sample "$COUNT live"
"$BUILD/peeksable" --toggle; sleep 1; sample "$COUNT hidden"
kill $(jobs -p)
