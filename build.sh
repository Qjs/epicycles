#!/usr/bin/env bash
set -euo pipefail

usage() {
    echo "Usage: $0 [native|web]"
    echo "  native  - Build for desktop (default)"
    echo "  web     - Build for browser via Emscripten"
    exit 1
}

TARGET="${1:-native}"

case "$TARGET" in
    native)
        cmake -B build -DCMAKE_BUILD_TYPE=Release
        cmake --build build -j
        ;;
    web)
        if ! command -v emcmake &>/dev/null; then
            echo "Error: emcmake not found. Run: source ~/tools/emsdk/emsdk_env.sh"
            exit 1
        fi
        emcmake cmake -B build-web -DCMAKE_BUILD_TYPE=Release
        cmake --build build-web -j
        echo ""
        echo "Web build complete: build-web/epicycles.html"
        echo "Serve with:  python3 -m http.server -d build-web 8080"
        ;;
    *)
        usage
        ;;
esac
