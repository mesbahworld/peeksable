#!/bin/bash
# Builds and unit-tests peeksable in a Podman container, for machines without the development packages.
# The result runs directly on the host. Usage: tools/build-in-container.sh [cmake options]
set -euo pipefail
cd "$(dirname "$0")/.."
exec tools/container.sh sh -c '
    cmake -S . -B build -G Ninja "$@" && cmake --build build &&
    QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
' sh "$@"
