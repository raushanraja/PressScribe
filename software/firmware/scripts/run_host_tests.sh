#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/host_tests/build"
cmake -S "$ROOT/host_tests" -B "$BUILD" "$@"
cmake --build "$BUILD"
ctest --test-dir "$BUILD" --output-on-failure
