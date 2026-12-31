#!/usr/bin/env bash
# Cross-build iONemu for Windows (x86_64) from Linux with MinGW-w64 (in an Ubuntu 24.04 container) and the Qt MinGW
# binaries fetched by aqtinstall:
#   aqt install-qt windows desktop 6.10.1 win64_mingw -m qtmultimedia -O qt
#   aqt install-qt linux   desktop 6.10.1 linux_gcc_64 -m qtmultimedia -O qt   (host tools)
# usage: release/build_windows.sh [source tree = this repo] [out = build-win]
# Why the container: Qt's MinGW binaries use msvcrt.dll, and so must the program. Memory passes between the two
# (a widget we create is deleted inside Qt), and each C runtime has its own heap on Windows, so a program built with a
# UCRT MinGW (Arch, MSYS2 ucrt64) crashes there, although it runs under Wine. Ubuntu 24.04's MinGW is GCC 13 with
# msvcrt, like Qt's own. The check before packaging refuses a mismatch.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$(cd "${1:-$ROOT}" && pwd)"
OUT="${2:-$ROOT/build-win}"; mkdir -p "$OUT"; OUT="$(cd "$OUT" && pwd)"
[ ! -e "$OUT/dist" ] || { echo "$OUT/dist exists: pass a fresh output folder (this script never deletes)"; exit 1; }
QT_VER="${QT_VER:-6.10.1}"
QT_ROOT="${QT_ROOT:-$ROOT/qt}"                          # where aqt put the Qt trees (any folder)
QT_TARGET="${QT_TARGET:-$QT_ROOT/$QT_VER/mingw_64}"
QT_HOST="${QT_HOST:-$QT_ROOT/$QT_VER/gcc_64}"
[ -d "$QT_TARGET" ] || { echo "missing $QT_TARGET (aqt install-qt windows desktop $QT_VER win64_mingw -m qtmultimedia)"; exit 1; }
[ -d "$QT_HOST" ] || { echo "missing $QT_HOST (aqt install-qt linux desktop $QT_VER linux_gcc_64 -m qtmultimedia)"; exit 1; }
docker run --rm -i -v "$SRC:/src:ro" -v "$QT_TARGET:/qtwin:ro" -v "$QT_HOST:/qthost:ro" -v "$ROOT/release:/release:ro" \
  -v "$OUT:/out" -e DEBIAN_FRONTEND=noninteractive -e OWNER="$(id -u):$(id -g)" ubuntu:24.04 bash -s <<'INNER'
set -euo pipefail
apt-get update -qq >/dev/null
apt-get install -y -qq --no-install-recommends g++-mingw-w64-x86-64-posix cmake ninja-build libglib2.0-0t64 libgl1 libegl1 \
  libxkbcommon0 libfontconfig1 libdbus-1-3 libzstd1 >/dev/null 2>&1   # the libraries are for Qt's host tools (moc, rcc)
echo "== toolchain: $(x86_64-w64-mingw32-g++ --version | head -1)"
cmake -S /src -B /tmp/b -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=/qtwin/lib/cmake/Qt6/qt.toolchain.cmake \
  -DQT_CHAINLOAD_TOOLCHAIN_FILE=/release/toolchain-mingw64.cmake -DQT_HOST_PATH=/qthost -DIONCORE_BUILD_TOOLS=ON >/dev/null
cmake --build /tmp/b
crt() { x86_64-w64-mingw32-objdump -p "$1" | sed -n 's/.*DLL Name: //p' | tr A-Z a-z | sed 's/^api-ms-win-crt-.*/ucrt/; s/^ucrtbase.*/ucrt/; s/^msvcrt.dll/msvcrt/' | grep -x -E 'ucrt|msvcrt' | sort -u | tr '\n' ' '; }
want="$(crt /qtwin/bin/Qt6Core.dll)"
for exe in frontend/ionemu ioncore/ionrun ioncore/ionrepair; do
  have="$(crt "/tmp/b/$exe.exe")"
  [ "$have" = "$want" ] || { echo "$exe.exe uses the C runtime '$have' but Qt uses '$want': they must match (see the top of this script)"; exit 1; }
  install -D -o "${OWNER%:*}" -g "${OWNER#*:}" "/tmp/b/$exe.exe" "/out/$exe.exe"
done
chown "$OWNER" /out/frontend /out/ioncore
echo "== C runtime: $want(program and Qt)"
INNER
# Package: the exe with the Qt DLLs and plugins it needs (a manual windeployqt; windeployqt.exe would need Wine)
DIST="$OUT/dist"
mkdir -p "$DIST/platforms" "$DIST/imageformats" "$DIST/multimedia" "$DIST/tls" "$DIST/iconengines" "$DIST/styles"
cp "$OUT/frontend/ionemu.exe" "$OUT/ioncore/ionrun.exe" "$OUT/ioncore/ionrepair.exe" "$DIST/"
for dll in Qt6Core Qt6Gui Qt6Widgets Qt6Network Qt6Svg Qt6Multimedia Qt6MultimediaWidgets; do cp "$QT_TARGET/bin/$dll.dll" "$DIST/"; done
# Qt's DLLs need the MinGW runtime they were built with (ours is linked statically into the exe)
for dll in libgcc_s_seh-1 libstdc++-6 libwinpthread-1; do cp "$QT_TARGET/bin/$dll.dll" "$DIST/"; done
cp "$QT_TARGET/bin/"{avcodec,avformat,avutil,swresample,swscale}-*.dll "$DIST/" 2>/dev/null || true   # Qt Multimedia's FFmpeg backend
cp "$QT_TARGET/plugins/platforms/qwindows.dll" "$DIST/platforms/"
cp "$QT_TARGET/plugins/imageformats/"{qjpeg,qsvg}.dll "$DIST/imageformats/" 2>/dev/null || true
cp "$QT_TARGET/plugins/iconengines/qsvgicon.dll" "$DIST/iconengines/" 2>/dev/null || true
cp "$QT_TARGET/plugins/multimedia/"*.dll "$DIST/multimedia/" 2>/dev/null || true
cp "$QT_TARGET/plugins/tls/"*.dll "$DIST/tls/" 2>/dev/null || true
cp "$QT_TARGET/plugins/styles/"*.dll "$DIST/styles/" 2>/dev/null || true
cp "$SRC/LICENSE" "$DIST/" 2>/dev/null || cp "$SRC/frontend/licenses/GPL-3.0.txt" "$DIST/LICENSE"
cp "$SRC/frontend/licenses/THIRD_PARTY.txt" "$SRC/frontend/licenses/LGPL-3.0.txt" "$DIST/"   # Qt is LGPL: its text travels with the DLLs
echo "Windows build in $DIST"; du -sh "$DIST"
