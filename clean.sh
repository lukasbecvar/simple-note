#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${BUILD_DIR:-build}"
CLEAN_ALL=0

usage() {
    cat <<USAGE
Usage: ./clean.sh [OPTIONS]

Remove the CMake build directory and package build directories.

Options:
  -b, --build-dir DIR  Build directory to remove (default: build)
  -a, --all            Also remove dist/ (built packages)
  -h, --help           Show this help

Environment overrides:
  BUILD_DIR
USAGE
}

die() {
    printf 'clean.sh: %s\n' "$*" >&2
    exit 2
}

need_value() {
    if (($# < 2)); then
        die "$1 requires a value"
    fi
}

while (($#)); do
    case "$1" in
        -b|--build-dir) need_value "$@"; BUILD_DIR="$2"; shift 2 ;;
        --build-dir=*) BUILD_DIR="${1#*=}"; shift ;;
        -a|--all) CLEAN_ALL=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) die "unknown argument '$1'" ;;
    esac
done

safe_remove() {
    local dir="$1"
    if [[ "$dir" != /* ]]; then
        dir="$ROOT_DIR/$dir"
    fi
    if command -v realpath >/dev/null 2>&1; then
        dir="$(realpath -m -- "$dir")"
    fi
    if [[ -z "$dir" || "$dir" == "/" || "$dir" == "$ROOT_DIR" || \
          "$dir" == "${HOME:-/nonexistent}" ]]; then
        die "refusing to remove unsafe directory '$dir'"
    fi
    if [[ ! -e "$dir" ]]; then
        return 1
    fi
    if [[ ! -d "$dir" ]]; then
        die "refusing to remove non-directory '$dir'"
    fi
    printf 'Removing %s\n' "$dir"
    rm -rf -- "$dir"
}

removed=0
safe_remove "$BUILD_DIR" && removed=1
shopt -s nullglob
for dir in "$ROOT_DIR"/build-package "$ROOT_DIR"/build-package-*; do
    safe_remove "$dir" && removed=1
done
if ((CLEAN_ALL)); then
    safe_remove "$ROOT_DIR/dist" && removed=1
fi

if ((removed == 0)); then
    printf 'Nothing to clean\n'
fi
exit 0
