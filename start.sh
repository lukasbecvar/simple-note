#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${BUILD_DIR:-build}"
REBUILD=0
APP_ARGS=()

usage() {
    cat <<USAGE
Usage: ./start.sh [OPTIONS] [-- APP_ARGS...]

Run Simple Note from the build directory. Builds it first (./build.sh,
tests skipped) when the binary does not exist yet.

Options:
  -r, --rebuild        Build again before starting (incremental)
  -b, --build-dir DIR  Build directory (default: build)
  -h, --help           Show this help

Everything after -- is passed to the application, for example:
  ./start.sh -- --config /tmp/test.ini --notes-dir ~/notes
USAGE
}

die() {
    printf 'start.sh: %s\n' "$*" >&2
    exit 2
}

while (($#)); do
    case "$1" in
        -r|--rebuild) REBUILD=1; shift ;;
        -b|--build-dir) (($# >= 2)) || die "$1 requires a value"; BUILD_DIR="$2"; shift 2 ;;
        --build-dir=*) BUILD_DIR="${1#*=}"; shift ;;
        -h|--help) usage; exit 0 ;;
        --) shift; APP_ARGS+=("$@"); break ;;
        *) APP_ARGS+=("$1"); shift ;;
    esac
done

if [[ "$BUILD_DIR" != /* ]]; then
    BUILD_DIR="$ROOT_DIR/$BUILD_DIR"
fi
binary="$BUILD_DIR/src/simple-note"

if ((REBUILD)) || [[ ! -x "$binary" ]]; then
    printf '==> Building\n'
    "$ROOT_DIR/build.sh" --skip-tests -b "$BUILD_DIR"
fi

[[ -x "$binary" ]] || die "executable not found: $binary"

printf '==> Starting %s\n' "$binary"
exec "$binary" "${APP_ARGS[@]+"${APP_ARGS[@]}"}"
