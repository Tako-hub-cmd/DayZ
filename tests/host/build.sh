#!/usr/bin/env bash
# Baut und startet die Prüfung der Host-Sitzung (reine Logik, ohne Windows). Voraussetzung: g++, nlohmann-json.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
json="${JSON_INCLUDE_DIR:-/home/user/deps/json/single_include}"
mkdir -p "$root/build-host"
g++ -std=c++20 -O1 -Wall -Wextra -I"$root/src" -I"$json" \
    "$root/tests/host/session_test.cpp" "$root/src/host/Session.cpp" "$root/src/config/Config.cpp" \
    "$root/src/core/Strings.cpp" "$root/src/stub/StubProvider.cpp" -o "$root/build-host/session_test"
"$root/build-host/session_test"
g++ -std=c++20 -O1 -Wall -Wextra -pthread -I"$root/src" -I"$json" \
    "$root/tests/host/auth_test.cpp" "$root/src/auth/Auth.cpp" -o "$root/build-host/auth_test"
"$root/build-host/auth_test"
