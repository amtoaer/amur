#!/usr/bin/env bash
# Pass the extracted compatibility tool directory and optionally the local game plugin.
set -euo pipefail
tests=$(dirname "$(realpath "$0")")
tool=$(realpath "${1:?expected a compatibility tool directory}")
test -x "$tool/proton"
plugin=
if [[ -n ${2:-} ]]; then
  plugin=$(realpath "$2")
  test -r "$plugin"
fi

work=$(mktemp -d /tmp/ge-verify.XXXXXXXX)
echo "Test directory $work"
cd "$work"
unset DISPLAY XAUTHORITY WAYLAND_DISPLAY WAYLAND_SOCKET WINEPREFIX WINE WINESERVER \
  WINEDLLOVERRIDES LD_LIBRARY_PATH DBUS_SESSION_BUS_ADDRESS NIRI_SOCKET
export HOME="$work" XDG_RUNTIME_DIR="$work"
export XDG_CACHE_HOME="$work/.cache" XDG_CONFIG_HOME="$work/.config" XDG_DATA_HOME="$work/.local/share"
export XAUTHORITY="$work/xvfb.auth"
python3 - <<'PY'
from pathlib import Path
from secrets import token_bytes
def field(data):
    return len(data).to_bytes(2, 'big') + data
Path('xvfb.auth').write_bytes(b'\xff\xff'+field(b'')*2+field(b'MIT-MAGIC-COOKIE-1')+field(token_bytes(16)))
PY
x86_64-w64-mingw32-g++ -std=c++17 -static -O2 "$tests/smoke.cpp" -o smoke.exe -ldcomp -ld3d11 -ldxgi -luuid
if [[ -n $plugin ]]; then
  x86_64-w64-mingw32-g++ -std=c++17 -static -O2 "$tests/plugin.cpp" -o plugin.exe -ld3d11 -ldxgi -luuid -lgdi32
  cc -O2 "$tests/observe.c" -o observe -lX11 -lXext -lXcomposite
fi
Xvfb -auth "$XAUTHORITY" -displayfd 3 -screen 0 1024x768x24 -nolisten tcp -noreset 3>display 2>xvfb.log &
xpid=$!
cleanup() {
  if [[ -n ${observer:-} ]]; then kill "$observer" 2>/dev/null || true; fi
  kill "$xpid" 2>/dev/null || true
  wait || true
}
trap cleanup EXIT
for i in {1..120}; do [[ -s display ]] && break; sleep .05; done
read -r id < display
[[ $id =~ ^[0-9]+$ ]]
kill -0 "$xpid"
export DISPLAY=":$id" GE_TEST_DISPLAY=":$id"
export VK_DRIVER_FILES="${VK_DRIVER_FILES:-/usr/share/vulkan/icd.d/lvp_icd.x86_64.json}"
export VK_ICD_FILENAMES="$VK_DRIVER_FILES"
test -r "$VK_DRIVER_FILES"
export STEAM_COMPAT_CLIENT_INSTALL_PATH="$work/steam" STEAM_COMPAT_DATA_PATH="$work/prefix" STEAM_COMPAT_INSTALL_PATH="$work"
export WINE_LAYERED_OVERLAY_ALPHA=1 PROTON_ENABLE_WAYLAND=0 GOGH_SINGLE_LAYER=1
export PROTONFIXES_DISABLE=1 PROTONFIXES_DISABLE_UPSCALERS=1 PYTHONDONTWRITEBYTECODE=1
export SteamAppId=0 SteamGameId=0 PROTON_LOG=1 PROTON_LOG_DIR="$work" DXVK_LOG_PATH="$work"
mkdir -p "$STEAM_COMPAT_CLIENT_INSTALL_PATH" "$STEAM_COMPAT_DATA_PATH" "$XDG_CACHE_HOME" "$XDG_CONFIG_HOME" "$XDG_DATA_HOME"
unset DXVK_CONFIG DXVK_CONFIG_FILE
timeout 130 "$tool/proton" run "$work/smoke.exe" default > unrelated.log 2>&1
DXVK_CONFIG='dxgi.enableDummyCompositionSwapchain = True' \
  timeout 130 "$tool/proton" run "$work/smoke.exe" dummy > dummy.log 2>&1
grep -Fq 'Creating dummy swap chain' smoke_dxgi.log
echo 'GE default and explicit dummy swapchain passed outside gogh'
cp smoke.exe gogh.exe
timeout 130 "$tool/proton" run "$work/gogh.exe" > smoke.log 2>&1
grep -Fq 'deferring surface to DirectComposition commit' gogh_dxgi.log
cmp "$tool/files/lib/wine/x86_64-windows/dcomp.dll" "$work/prefix/pfx/drive_c/windows/system32/dcomp.dll"
cmp "$tool/files/lib/wine/dxvk/x86_64-windows/dxgi.dll" "$work/prefix/pfx/drive_c/windows/system32/dxgi.dll"
echo 'Both DLLs matched the fresh prefix and both composition passes completed'
if [[ -z $plugin ]]; then exit 0; fi

kill -0 "$xpid"
./observe >pixels.log &
observer=$!
mv plugin.exe gogh.exe
timeout 130 "$tool/proton" run "$work/gogh.exe" "Z:${plugin//\//\\}" "Z:${work//\//\\}\\result.log" 110 > plugin.log 2>&1
cat result.log
[[ $(grep -c 'frame 109 .*presented=1' result.log) == 2 ]]
grep -Fq '[Simulated Unity main] depth=32 center=ffff0000 corner=00000000 input=1,0' pixels.log
grep -Fq '[Simulated Unity main] depth=32 center=ff00ff00 corner=00000000 input=1,0' pixels.log
if grep -vF '[Simulated Unity main]' pixels.log; then
  echo 'Unexpected second visible 320x240 window' >&2
  exit 1
fi
echo 'Plugin presented both passes with one visible window and a shaped input region'
