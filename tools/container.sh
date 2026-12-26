#!/bin/bash
# Runs a command in the build container, creating its image the first time.
# Usage: tools/container.sh <command> [argument...]
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
fedora=$(. /etc/os-release && echo "$VERSION_ID")
# Named after its recipe, so that a changed recipe gives a new image.
image=peeksable-build:$fedora-$(sha256sum "$root/tools/Containerfile" | head -c 8)

podman image exists "$image" ||
    podman build -t "$image" --build-arg FEDORA="$fedora" -f "$root/tools/Containerfile" "$root/tools"
exec podman run --rm --security-opt label=disable -v "$root:$root" -w "$root" "$image" "$@"
