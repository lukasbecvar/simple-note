#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${BUILD_DIR:-build}"
BUILD_TYPE="${BUILD_TYPE:-Release}"
GENERATOR="${GENERATOR:-Ninja}"
GENERATOR_EXPLICIT=0
JOBS="${JOBS:-2}"
WERROR="${WERROR:-OFF}"
BUILD_TESTING="${BUILD_TESTING:-ON}"
RUN_TESTS=1
CLEAN_FIRST=0
VERSION="${VERSION:-}"
DOCKER="${DOCKER:-auto}"
DOCKER_CPUS="${DOCKER_CPUS:-2}"
DOCKER_MEMORY="${DOCKER_MEMORY:-4g}"
REBUILD_IMAGE=0
DOCKER_IMAGE="${DOCKER_IMAGE:-simple-note-build-debian}"
CMAKE_EXTRA=()

usage() {
    cat <<USAGE
Usage: ./build.sh [OPTIONS] [CMAKE_ARGS...]

Build Simple Note as a native Linux binary (build/src/simple-note).

Options:
  -c, --clean              Run ./clean.sh before configuring
  -b, --build-dir DIR      Build directory (default: build)
  -t, --build-type TYPE    CMake build type (default: Release)
  -g, --generator NAME     CMake generator (default: Ninja)
  -j, --jobs N             Parallel build jobs (default: 2, the machine is shared)
      --version VER        Application version (X.Y.Z)
      --werror             Treat compiler warnings as errors
      --no-werror          Allow warnings (default)
      --tests              Build tests and run them after the build (default)
      --no-tests           Do not build tests
      --skip-tests         Build tests but do not run them
      --docker             Build inside Docker (Ubuntu image, docker/debian.Dockerfile)
      --no-docker, --local Build directly on the host without Docker
      --rebuild-image      Rebuild the Docker build image before building
      --                   Pass remaining arguments directly to cmake
  -h, --help               Show this help

By default, Docker is used automatically when the host has no Qt 6 development files.

Environment overrides:
  BUILD_DIR BUILD_TYPE GENERATOR JOBS WERROR BUILD_TESTING VERSION DOCKER DOCKER_IMAGE DOCKER_CPUS DOCKER_MEMORY
USAGE
}

die() {
    printf 'build.sh: %s\n' "$*" >&2
    exit 2
}

need_value() {
    if (($# < 2)); then
        die "$1 requires a value"
    fi
}

host_has_qt() {
    # Qt 6 development files (CMake package configs) for the modules we need.
    local dir
    for dir in /usr/lib/*/cmake /usr/lib64/cmake /usr/lib/cmake /usr/local/lib/cmake $(tr ":" " " <<<"${CMAKE_PREFIX_PATH:-}"); do
        if [[ -f "$dir/Qt6Quick/Qt6QuickConfig.cmake" || -f "$dir/lib/cmake/Qt6Quick/Qt6QuickConfig.cmake" ]]; then
            return 0
        fi
    done
    return 1
}

while (($#)); do
    case "$1" in
        -c|--clean) CLEAN_FIRST=1; shift ;;
        -b|--build-dir) need_value "$@"; BUILD_DIR="$2"; shift 2 ;;
        --build-dir=*) BUILD_DIR="${1#*=}"; shift ;;
        -t|--build-type) need_value "$@"; BUILD_TYPE="$2"; shift 2 ;;
        --build-type=*) BUILD_TYPE="${1#*=}"; shift ;;
        -g|--generator) need_value "$@"; GENERATOR="$2"; GENERATOR_EXPLICIT=1; shift 2 ;;
        --generator=*) GENERATOR="${1#*=}"; GENERATOR_EXPLICIT=1; shift ;;
        -j|--jobs) need_value "$@"; JOBS="$2"; shift 2 ;;
        --jobs=*) JOBS="${1#*=}"; shift ;;
        --version) need_value "$@"; VERSION="$2"; shift 2 ;;
        --version=*) VERSION="${1#*=}"; shift ;;
        --werror) WERROR=ON; shift ;;
        --no-werror) WERROR=OFF; shift ;;
        --tests) BUILD_TESTING=ON; RUN_TESTS=1; shift ;;
        --no-tests) BUILD_TESTING=OFF; RUN_TESTS=0; shift ;;
        --skip-tests) RUN_TESTS=0; shift ;;
        --docker) DOCKER=1; shift ;;
        --no-docker|--local) DOCKER=0; shift ;;
        --rebuild-image) REBUILD_IMAGE=1; DOCKER=1; shift ;;
        --) shift; CMAKE_EXTRA+=("$@"); break ;;
        -h|--help) usage; exit 0 ;;
        *) CMAKE_EXTRA+=("$1"); shift ;;
    esac
done

if [[ -n "$JOBS" && ! "$JOBS" =~ ^[1-9][0-9]*$ ]]; then
    die "jobs must be a positive integer, got '$JOBS'"
fi
if [[ -n "$VERSION" ]]; then
    VERSION="${VERSION#v}"
    [[ "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "version must look like X.Y.Z, got '$VERSION'"
fi

if [[ "$BUILD_TESTING" == "OFF" ]]; then
    RUN_TESTS=0
fi

if [[ -n "${SIMPLENOTE_IN_DOCKER:-}" || -f /.dockerenv ]]; then
    DOCKER=0
elif [[ "$DOCKER" == "auto" ]]; then
    if host_has_qt; then
        DOCKER=0
    elif command -v docker >/dev/null 2>&1; then
        DOCKER=1
    else
        DOCKER=0
    fi
fi

if ((DOCKER)); then
    if ! command -v docker >/dev/null 2>&1; then
        die "docker is required for --docker builds"
    fi
    if ((REBUILD_IMAGE)) || ! docker image inspect "$DOCKER_IMAGE" >/dev/null 2>&1; then
        printf '==> Building Docker image (%s)\n' "$DOCKER_IMAGE"
        docker build -f "$ROOT_DIR/docker/debian.Dockerfile" -t "$DOCKER_IMAGE" "$ROOT_DIR/docker"
    fi
    docker_args=(./build.sh --no-docker -b "$BUILD_DIR" -t "$BUILD_TYPE" -g "$GENERATOR")
    ((CLEAN_FIRST)) && docker_args+=(--clean)
    [[ "$WERROR" == "ON" ]] && docker_args+=(--werror)
    [[ "$BUILD_TESTING" == "OFF" ]] && docker_args+=(--no-tests)
    [[ "$RUN_TESTS" == "0" && "$BUILD_TESTING" == "ON" ]] && docker_args+=(--skip-tests)
    [[ -n "$JOBS" ]] && docker_args+=(-j "$JOBS")
    [[ -n "$VERSION" ]] && docker_args+=(--version "$VERSION")
    if ((${#CMAKE_EXTRA[@]})); then
        docker_args+=(--)
        docker_args+=("${CMAKE_EXTRA[@]}")
    fi
    printf '==> Running build in Docker (%s)\n' "$DOCKER_IMAGE"
    docker run --rm --cpus="$DOCKER_CPUS" --memory="$DOCKER_MEMORY" -e SIMPLENOTE_IN_DOCKER=1 -e HOME=/tmp -e CTEST_ARGS -u "$(id -u):$(id -g)" \
        -v "$ROOT_DIR:/work" -w /work "$DOCKER_IMAGE" "${docker_args[@]}"
    host_build_dir="$BUILD_DIR"
    [[ "$host_build_dir" != /* ]] && host_build_dir="$ROOT_DIR/$host_build_dir"
    printf '==> Ready: %s\n' "$host_build_dir/src/simple-note"
    exit 0
fi

if ((GENERATOR_EXPLICIT == 0)) && [[ "$GENERATOR" == "Ninja" ]] && \
   ! command -v ninja >/dev/null 2>&1; then
    printf 'ninja not found; using Unix Makefiles instead\n'
    GENERATOR="Unix Makefiles"
fi

if [[ "$BUILD_DIR" != /* ]]; then
    BUILD_DIR="$ROOT_DIR/$BUILD_DIR"
fi
if command -v realpath >/dev/null 2>&1; then
    BUILD_DIR="$(realpath -m -- "$BUILD_DIR")"
fi

if [[ -z "$BUILD_DIR" || "$BUILD_DIR" == "/" || \
      "$BUILD_DIR" == "$ROOT_DIR" || "$BUILD_DIR" == "${HOME:-/nonexistent}" ]]; then
    die "refusing to use unsafe build directory '$BUILD_DIR'"
fi
export BUILD_DIR

if ((CLEAN_FIRST)); then
    printf '==> Cleaning\n'
    "$ROOT_DIR/clean.sh" -b "$BUILD_DIR"
elif [[ -f "$BUILD_DIR/CMakeCache.txt" ]]; then
    # A cache from another source path (e.g. created inside Docker under /work).
    cached_src="$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$BUILD_DIR/CMakeCache.txt" | head -n 1)"
    if [[ -n "$cached_src" && "$cached_src" != "$ROOT_DIR" ]]; then
        printf '==> Cleaning stale build cache (%s != %s)\n' "$cached_src" "$ROOT_DIR"
        "$ROOT_DIR/clean.sh" -b "$BUILD_DIR"
    fi
fi

configure_cmd=(
    cmake
    -S "$ROOT_DIR"
    -B "$BUILD_DIR"
    -G "$GENERATOR"
    "-DCMAKE_BUILD_TYPE=$BUILD_TYPE"
    "-DSIMPLENOTE_WERROR=$WERROR"
    "-DSIMPLENOTE_BUILD_TESTS=$BUILD_TESTING"
)
if [[ -n "$VERSION" ]]; then
    configure_cmd+=("-DSIMPLENOTE_VERSION=$VERSION")
fi
if ((${#CMAKE_EXTRA[@]})); then
    configure_cmd+=("${CMAKE_EXTRA[@]}")
fi

printf '==> Configuring (%s, %s)\n' "$BUILD_TYPE" "$GENERATOR"
"${configure_cmd[@]}"

build_cmd=(nice -n 19 cmake --build "$BUILD_DIR" --parallel)
if [[ -n "$JOBS" ]]; then
    build_cmd+=("$JOBS")
fi

printf '==> Building\n'
"${build_cmd[@]}"

if ((RUN_TESTS)); then
    printf '==> Testing\n'
    QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
        ctest --test-dir "$BUILD_DIR" --output-on-failure ${CTEST_ARGS:-}
fi

binary="$BUILD_DIR/src/simple-note"
if [[ -x "$binary" ]]; then
    # Inside Docker the outer build.sh prints the path as seen from the host.
    [[ -z "${SIMPLENOTE_IN_DOCKER:-}" ]] && printf '==> Ready: %s\n' "$binary"
    exit 0
else
    printf 'build.sh: build finished but executable was not found\n' >&2
    exit 1
fi
