#!/usr/bin/env bash
# Builds in containers; needs only podman.
#   ./build.sh          VST3, LV2 and CLAP for Linux, in dist/linux
#   ./build.sh windows  the same for Windows, in dist/windows
#   ./build.sh test     runs the engine tests on Linux
#   ./build.sh release  Linux and Windows, and a zip of each in dist
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"

[ -e deps/ready ] || ./deps.sh

# system, script
in_container() {
  podman build -q -t "desmack-$1" - < "containers/$1.Containerfile" > /dev/null
  podman run --rm --security-opt label=disable -v "$PWD:$PWD" -w "$PWD" "desmack-$1" bash -ec "$2"
}

# system, ninja targets, cmake options
compile() {
  in_container "$1" "
    mkdir -p build/$1
    cmake -G Ninja -B build/$1 -DCMAKE_BUILD_TYPE=Release -DIPLUG_DEPLOY_PLUGINS=OFF -Wno-dev ${3:-} > build/$1/configure.log 2>&1 || { cat build/$1/configure.log; exit 1; }
    ninja -C build/$1 $2"
}

plugins="DeSmack-vst3 DeSmack-lv2 DeSmack-clap"

linux() {
  compile linux "$plugins"
  in_container linux 'rm -rf dist/linux; mkdir -p dist/linux; cp -r build/linux/out/DeSmack.* dist/linux/
    find dist/linux \( -name "*.so" -o -name "*.clap" \) -type f -exec strip {} +'
}

windows() {
  compile windows "$plugins" "-DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=AMD64 \
    -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ -DCMAKE_RC_COMPILER=/compat/bin/windres \
    -DCMAKE_C_FLAGS='-isystem /compat/include' -DCMAKE_CXX_FLAGS='-isystem /compat/include' -DCMAKE_MODULE_LINKER_FLAGS=-L/compat/lib"
  in_container windows 'rm -rf dist/windows; mkdir -p dist/windows; cp -r build/windows/out/DeSmack.* dist/windows/
    find dist/windows -name "*.dll.a" -delete
    find dist/windows \( -name "*.dll" -o -name "*.clap" -o -name "DeSmack.vst3" \) -type f -exec x86_64-w64-mingw32-strip {} +'
}

# system, install folders
package() {
  local version dir sdks=deps/iPlug2/Dependencies
  version=$(sed -n 's/^project(.* VERSION \(.*\))/\1/p' CMakeLists.txt)
  dir=DeSmack-$version-$1-x86_64
  rm -rf "dist/$dir" "dist/$dir.zip"
  cp -r "dist/$1" "dist/$dir"
  printf 'DeSmack %s\n\nCopy the format your DAW uses, then rescan plugins:\n\n%s\n' "$version" "$2" > "dist/$dir/INSTALL.txt"
  for file in LICENSE model/LICENSE deps/iPlug2/LICENSE.txt $sdks/IPlug/VST3_SDK/pluginterfaces/LICENSE.txt $sdks/IPlug/CLAP_SDK/LICENSE \
      $sdks/IPlug/CLAP_HELPERS/LICENSE deps/lv2/COPYING $sdks/IGraphics/NanoVG/LICENSE.txt $sdks/IGraphics/NanoSVG/LICENSE.txt resources/fonts/LICENSE.txt; do
    printf '======== %s ========\n\n' "${file#deps/}"; cat "$file"; echo
  done > "dist/$dir/LICENSES.txt"
  in_container linux "cd dist && cmake -E tar cf $dir.zip --format=zip $dir"
  rm -r "dist/$dir"
  echo "dist/$dir.zip"
}

case ${1:-linux} in
  linux) linux ;;
  windows) windows ;;
  test) compile linux engine_test && in_container linux build/linux/engine_test ;;
  release)
    linux
    windows
    package linux '  DeSmack.vst3   ~/.vst3
  DeSmack.lv2    ~/.lv2
  DeSmack.clap   ~/.clap'
    package windows '  DeSmack.vst3   C:\Program Files\Common Files\VST3
  DeSmack.lv2    C:\Program Files\Common Files\LV2
  DeSmack.clap   C:\Program Files\Common Files\CLAP' ;;
  *) sed -n '2,6s/^# *//p' "$0"; exit 1 ;;
esac
