#!/bin/sh
# Builds and tests SSU inside the KDE SDK, the same compiler and Qt the Flatpak
# ships with. Usage: ./build.sh [debug|asan] [ctest args...]
set -e
cd "$(dirname "$0")"
kind=${1:-debug}; [ $# -gt 0 ] && shift
case $kind in
    debug) flags="-DCMAKE_BUILD_TYPE=Debug" ;;
    # LeakSanitizer needs ptrace, which the Flatpak sandbox blocks; ASan and UBSan still run.
    asan)  flags="-DCMAKE_BUILD_TYPE=Debug -DSSU_SANITIZE=ON"; export ASAN_OPTIONS=detect_leaks=0 ;;
    *) echo "unknown build kind: $kind" >&2; exit 2 ;;
esac
exec flatpak run --filesystem=home --env=ASAN_OPTIONS=${ASAN_OPTIONS:-}  --command=sh org.kde.Sdk//6.11 -c "
    cmake -S . -B build-$kind -G Ninja $flags >/dev/null &&
    cmake --build build-$kind &&
    QT_QPA_PLATFORM=offscreen ctest --test-dir build-$kind --output-on-failure $*"
