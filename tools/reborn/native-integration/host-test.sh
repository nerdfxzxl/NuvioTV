#!/usr/bin/env bash
set -euo pipefail
legacy="$(realpath "$1")"
root="$(cd "$(dirname "$0")" && pwd)"
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
test -n "${JAVA_HOME:-}"
cc -std=c11 -Wall -Wextra -Werror -I"$root" "$root/dpad_gestures.c" "$root/test/dpad_gestures_test.c" -lm -o "$out/dpad-test"
"$out/dpad-test"
cc -std=c11 -Wall -Wextra -Werror -DNV_ANDROID -I"$root" -I"$legacy/src" "$root/catalog_wire.c" "$root/catalog_mailbox.c" "$root/test/catalog_mailbox_test.c" -pthread -o "$out/mailbox-test"
"$out/mailbox-test"
cc -shared -fPIC -O2 -Wall -Wextra -Werror -DNV_TOUCH_UI -DNV_ANDROID \
  -I"$JAVA_HOME/include" -I"$JAVA_HOME/include/linux" -I"$legacy/src" \
  "$root/bridge.c" "$root/catalog_wire.c" "$root/catalog_mailbox.c" "$root/home_action.c" "$legacy/src/layout.c" "$legacy/src/focus.c" \
  -pthread -o "$out/libreborn_legacy_home.so"
javac -d "$out" "$root/test/LegacyNativeBridge.java"
java -cp "$out" com.nuvio.tv.nativeui.LegacyNativeBridge "$out/libreborn_legacy_home.so"

# Run the actual Kotlin packet encoder through the actual C decoder.
project="$(cd "$root/../../.." && pwd)"
native="$project/app/src/main/java/com/nuvio/tv/nativeui"
kotlinc "$native/NativeHomeSnapshot.kt" "$native/NativeHomeArtworkRegistry.kt" "$native/LegacyNativeBridge.kt" \
    "$root/test/NativeCatalogCases.kt" -include-runtime -d "$out/catalog.jar"
java -jar "$out/catalog.jar" "$out/libreborn_legacy_home.so"
