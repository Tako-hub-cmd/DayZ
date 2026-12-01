#!/usr/bin/env bash
# Nativer Build des Headless-Snapshot-Tests (Linux). Voraussetzung: cmake, ninja, g++, libfreetype-dev
# (apt-get install libfreetype-dev). Quellen von Dear ImGui (docking, 1.92+), nlohmann-json und cgltf
# werden über Umgebungsvariablen gefunden.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
deps="${DEPS_DIR:-/home/user/deps}"
cmake -S "$root/tests/snapshot" -B "$root/build-snapshot" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DIMGUI_DIR="${IMGUI_DIR:-$deps/imgui}" \
    -DJSON_INCLUDE_DIR="${JSON_INCLUDE_DIR:-$deps/json/single_include}" \
    -DCGLTF_INCLUDE_DIR="${CGLTF_INCLUDE_DIR:-$deps/cgltf}" >/dev/null
cmake --build "$root/build-snapshot"
