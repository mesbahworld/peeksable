#!/bin/bash
# Builds an RPM package for this Fedora release, in the build container. Result: dist/peeksable-*.rpm
set -euo pipefail
cd "$(dirname "$0")/.."
tools/container.sh sh -c '
    cmake -S . -B build-rpm -G Ninja -DBUILD_TESTING=OFF -DCMAKE_INSTALL_PREFIX=/usr &&
    cmake --build build-rpm && cd build-rpm && cpack -G RPM
' > /dev/null
mkdir -p dist && rm -f dist/peeksable-*.rpm
mv build-rpm/peeksable-*.rpm dist/
ls dist/peeksable-*.rpm
