#!/bin/bash
# Builds peeksable in a Podman container, for machines without the development packages.
# The result runs directly on the host. Usage: tools/build-in-container.sh [cmake options]
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
fedora=$(. /etc/os-release && echo "$VERSION_ID")
image=peeksable-build:$fedora

podman image exists "$image" ||
    podman build -t "$image" --build-arg FEDORA="$fedora" -f "$root/tools/Containerfile" "$root/tools"

podman run --rm --security-opt label=disable -v "$root:$root" -w "$root" "$image" sh -c '
    cmake -S . -B build -G Ninja "$@" && cmake --build build &&
    QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
' sh "$@"
