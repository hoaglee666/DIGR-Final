#!/usr/bin/env bash
set -Eeuo pipefail

ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${BUILD_DIR:-${ROOT_DIR}/build}"
BUILD_TYPE="${CMAKE_BUILD_TYPE:-Debug}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)}"
MODE="${1:-all}"

configure_project() {
    echo "==> Configuring project"
    cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" \
        -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" -DBUILD_TESTING=ON
}
build_project() {
    echo "==> Building application and tests"
    cmake --build "${BUILD_DIR}" --parallel "${JOBS}"
}
run_tests() {
    echo "==> Running all automated tests"
    ctest --test-dir "${BUILD_DIR}" --output-on-failure
}
run_application() {
    local executable="${BUILD_DIR}/dijkstra"
    if [[ ! -x "${executable}" ]]; then
        echo "Error: executable not found: ${executable}" >&2
        echo "Run './run.sh build' first." >&2
        exit 1
    fi
    echo "==> Launching Dijkstra Visualization"
    exec "${executable}"
}

case "${MODE}" in
    all)
        configure_project
        build_project
        run_tests
        run_application
        ;;
    build)
        configure_project
        build_project
        ;;
    test)
        configure_project
        build_project
        run_tests
        ;;
    run)
        run_application
        ;;
    *)
        echo "Usage: ./run.sh [all|build|test|run]" >&2
        echo "  all   Configure, build, test, then launch (default)" >&2
        echo "  build Configure and compile application and tests" >&2
        echo "  test  Configure, compile, and run all automated tests" >&2
        echo "  run   Launch the existing build without rebuilding" >&2
        exit 2
        ;;
esac
