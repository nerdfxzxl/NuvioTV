#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
sdk="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"
test -n "$sdk" || { echo "Android SDK path is required" >&2; exit 1; }
cmake="$sdk/cmake/3.22.1/bin/cmake"
ndk="$sdk/ndk/29.0.14206865"
src="${REBORN_SDL_CACHE:-/tmp/reborn-sdl}"
mkdir -p "$src"
for spec in "SDL:2.30.9:SDL2" "SDL_ttf:2.22.0:SDL2_ttf"; do
  IFS=: read -r repository version prefix <<< "$spec"
  if [[ ! -d "$src/$prefix-$version" ]]; then
    curl -fLsS --retry 3 "https://github.com/libsdl-org/$repository/releases/download/release-$version/$prefix-$version.tar.gz" | tar xz -C "$src"
  fi
done
out=app/build/generated/reborn-home/jniLibs
for abi in "${@:-armeabi-v7a}"; do
  b="/tmp/reborn-home-$abi"
  "$cmake" -S native/reborn-home -B "$b" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$abi" -DANDROID_PLATFORM=android-24 -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER_LAUNCHER="$(command -v ccache || true)" \
    -DRH_SDL_INCLUDE="$src/SDL2-2.30.9/include" -DRH_TTF_INCLUDE="$src/SDL2_ttf-2.22.0"
  "$cmake" --build "$b" --parallel 2
  for lib in foundation graphics cache services runtime; do test -s "$b/libreborn_home_$lib.a"; done
  test -s "$b/libreborn_home.so"
  nm="$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-nm"
  "$nm" -D --defined-only "$b/libreborn_home.so" > "$b/exports.txt"
  for method in Create Configure Attach Detach Destroy Begin Submit Frame Key Activate Request Touch CancelInput Top VideoFrame MenuMask Profile Hold; do
    grep -q "Java_com_nuvio_tv_nativeui_NativeHomeEngine_native$method$" "$b/exports.txt"
  done
  mkdir -p "$out/$abi"
  cp "$b/libreborn_home.so" "$out/$abi/libreborn_home.so"
done
python3 tools/reborn/stage-home-fonts.py
