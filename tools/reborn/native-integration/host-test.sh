#!/usr/bin/env bash
set -euo pipefail
legacy="$(realpath "$1")"
root="$(cd "$(dirname "$0")" && pwd)"
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
test -n "${JAVA_HOME:-}"
cc -shared -fPIC -O2 -Wall -Wextra -Werror -DNV_TOUCH_UI -DNV_ANDROID \
  -I"$JAVA_HOME/include" -I"$JAVA_HOME/include/linux" -I"$legacy/src" \
  "$root/bridge.c" "$legacy/src/layout.c" "$legacy/src/focus.c" \
  -pthread -o "$out/libreborn_legacy_home.so"
javac -d "$out" "$root/test/LegacyNativeBridge.java"
java -cp "$out" com.nuvio.tv.nativeui.LegacyNativeBridge "$out/libreborn_legacy_home.so"
