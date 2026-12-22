#!/usr/bin/env bash
# Run with dbus-run-session. Xvfb is only the host for nested niri.
set -euo pipefail
tests=$(dirname "$(realpath "$0")")
tool=$(realpath "${1:?expected a compatibility tool directory}")
plugin=$(realpath "${2:?expected DesktopCompositionWin.dll path}")
uni=$(dirname "$plugin")/LibUniWinC.dll
test -x "$tool/proton"
test -r "$plugin"
test -r "$uni"
scale=${3:-1.6}
[[ $scale == 1 || $scale == 1.6 ]]
size=${4:-monitor}
[[ $size == monitor || $size == small || $size == 4k ]]
layer=${GOGH_WAYLAND_LAYER_SHELL:-1}
[[ $layer == 0 || $layer == 1 ]]
if [[ ${GE_TEST_ROOM:-0} == 1 ]]; then
  [[ $size != small && ${WAYLANDDRV_FOCUS_LOSS:-1} != 0 ]]
else
  unset GE_TEST_ROOM
fi
if [[ ${GE_TEST_HANDLE:-0} != 1 ]]; then unset GE_TEST_HANDLE; fi
if [[ -n ${GE_TEST_STALL:-} ]]; then
  [[ $layer == 1 && $size == monitor && $GE_TEST_STALL =~ ^(layer|resize)$ ]]
  export GE_TEST_VSYNC=1
fi
if [[ ${GE_TEST_MASK:-0} == 1 ]]; then
  if [[ $layer != 1 || $size == small ]]; then
    echo 'GE_TEST_MASK=1 requires a monitor or 4k layer test' >&2
    exit 1
  fi
else
  unset GE_TEST_MASK
fi
requested_layer=${GOGH_WAYLAND_LAYER:-top}
expected_layer=Top
if [[ ${requested_layer,,} == overlay ]]; then expected_layer=Overlay; fi
screen=1500x960x24
if [[ $size == 4k ]]; then screen=3840x2160x24; fi
work=$(mktemp -d /tmp/gogh-wayland.XXXXXXXX)
echo "Test directory $work"
cd "$work"
unset DISPLAY XAUTHORITY WAYLAND_DISPLAY WAYLAND_SOCKET WINEPREFIX WINE WINESERVER \
  WINEDLLOVERRIDES LD_LIBRARY_PATH NIRI_SOCKET XDG_SESSION_ID XDG_ACTIVATION_TOKEN
export HOME="$work" XDG_RUNTIME_DIR="$work" XDG_SESSION_TYPE=x11
export XDG_CACHE_HOME="$work/.cache" XDG_CONFIG_HOME="$work/.config" XDG_DATA_HOME="$work/.local/share"
export XAUTHORITY="$work/xvfb.auth" LIBGL_ALWAYS_SOFTWARE=1 GE_TEST_TOKEN="gogh-$(mcookie)"
python3 - <<'PY'
from pathlib import Path
from secrets import token_bytes
def field(data):
    return len(data).to_bytes(2, 'big') + data
Path('xvfb.auth').write_bytes(b'\xff\xff'+field(b'')*2+field(b'MIT-MAGIC-COOKIE-1')+field(token_bytes(16)))
PY
# The temporary process must match the same executable check as the Steam game.
if [[ ${GE_TEST_DEFAULTS:-0} == 1 ]]; then
  x86_64-w64-mingw32-g++ -std=c++17 -static -O2 "$tests/wayland-defaults.cpp" -o gogh.exe -ldcomp -ld3d11 -ldxgi -luuid
else
  x86_64-w64-mingw32-g++ -std=c++17 -static -mwindows -O2 "$tests/plugin.cpp" -o gogh.exe -ld3d11 -ldxgi -luuid -lgdi32
fi
cc -O2 "$tests/wayland-click.c" -o click -lX11 -lXtst
Xvfb -auth "$XAUTHORITY" -displayfd 3 -screen 0 "$screen" -nolisten tcp -noreset 3>display 2>xvfb.log &
xpid=$!
cleanup() {
  for pid in "${game:-}" "${bg:-}" "${npid:-}" "$xpid"; do
    if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; fi
  done
  wait || true
}
trap cleanup EXIT
for i in {1..100}; do [[ -s display ]] && break; sleep .05; done
read -r id < display
[[ $id =~ ^[0-9]+$ ]]
kill -0 "$xpid"
export DISPLAY=":$id" GE_TEST_DISPLAY=":$id"
./click mark

cat > nested.kdl <<KDL
xwayland-satellite { off; }
animations { off; }
layout {
    gaps 0
    border { off; }
    focus-ring { off; }
    default-column-width { proportion 1.0; }
}
output "winit" { scale $scale; }
window-rule {
    match title="Simulated Unity main"
    open-floating true
    default-floating-position x=0 y=0 relative-to="top-left"
}
window-rule {
    match title="Background"
    open-floating false
}
KDL
niri -c "$work/nested.kdl" >niri.log 2>&1 &
npid=$!
for i in {1..120}; do
  socket=$(find "$work" -type s -name "niri.*.$npid.sock" -print -quit)
  [[ -n $socket ]] && break
  sleep .05
done
[[ -S $socket ]]
export NIRI_SOCKET="$socket"
socket=${socket##*/niri.}
export WAYLAND_DISPLAY="${socket%.$npid.sock}"
[[ -S $work/$WAYLAND_DISPLAY ]]
if [[ $size == 4k ]]; then
  for i in {1..100}; do
    ./click resize && break
    sleep .05
  done
  for i in {1..100}; do
    if niri msg -j outputs | jq -e '.winit.logical | .width * .scale == 3840 and .height * .scale == 2160' >/dev/null; then
      break
    fi
    sleep .05
  done
  niri msg -j outputs | jq -ce '.winit.logical | select(.width * .scale == 3840 and .height * .scale == 2160)'
fi
WAYLAND_DEBUG=client DBUS_SESSION_BUS_ADDRESS=disabled: GTK_A11Y=none GDK_BACKEND=wayland GSK_RENDERER=cairo \
  zenity --info --text=background --title=Background --width=670 --height=460 >background.log 2>&1 &
bg=$!
focused() {
  niri msg -j focused-window | jq -er '.title'
}
await_focus() {
  for i in {1..100}; do
    if [[ $(focused) == "$1" ]]; then return; fi
    kill -0 "$bg"
    sleep .03
  done
  echo "Expected focus on $1" >&2
  niri msg -j windows >&2
  return 1
}
# Wait for the lower window to be mapped before starting the test.
await_focus Background
export VK_DRIVER_FILES="${VK_DRIVER_FILES:-/usr/share/vulkan/icd.d/lvp_icd.x86_64.json}"
export VK_ICD_FILENAMES="$VK_DRIVER_FILES"
export STEAM_COMPAT_CLIENT_INSTALL_PATH="$work/steam" STEAM_COMPAT_DATA_PATH="$work/prefix" STEAM_COMPAT_INSTALL_PATH="$work"
# Exercise the same defaults as the recommended Steam launch option.
export PROTON_ENABLE_WAYLAND=1
export PROTONFIXES_DISABLE=1 PROTONFIXES_DISABLE_UPSCALERS=1 PYTHONDONTWRITEBYTECODE=1
export SteamAppId=0 SteamGameId=0 PROTON_LOG=1 PROTON_LOG_DIR="$work" DXVK_LOG_PATH="$work"
mkdir -p "$STEAM_COMPAT_CLIENT_INSTALL_PATH" "$STEAM_COMPAT_DATA_PATH" "$XDG_CACHE_HOME" "$XDG_CONFIG_HOME" "$XDG_DATA_HOME"
unset DXVK_CONFIG DXVK_CONFIG_FILE
if [[ ${GE_TEST_DEFAULTS:-0} == 1 ]]; then
  cp gogh.exe control.exe
  for mode in default no-input double no-alpha other; do
    unset WINE_LAYERED_OVERLAY_ALPHA GOGH_SINGLE_LAYER GOGH_WAYLAND_ALPHA_INPUT GOGH_WAYLAND_DAMAGE
    exe=gogh
    case "$mode" in
      no-input) export GOGH_WAYLAND_ALPHA_INPUT=0 ;;
      double) export GOGH_SINGLE_LAYER=0 ;;
      no-alpha) export WINE_LAYERED_OVERLAY_ALPHA=0 ;;
      other) exe=control ;;
    esac
    timeout -k 5 60 "$tool/proton" run "$work/$exe.exe" "$mode" >"$mode.log" 2>&1
    mv "${exe}_d3d11.log" "$mode-d3d11.log"
    grep -Fq 'Presenter: Actual swapchain properties' "$mode-d3d11.log"
    if grep -Fq 'Layered overlay: compositeAlpha' "$mode-d3d11.log"; then
      [[ $mode != other && $mode != no-alpha ]]
    else
      [[ $mode == other || $mode == no-alpha ]]
    fi
    echo "Wayland defaults passed ($mode)"
  done
  exit 0
fi
WAYLAND_DEBUG=client timeout -k 5 95 "$tool/proton" run "$work/gogh.exe" "Z:${plugin//\//\\}" "Z:${work//\//\\}\\result.log" \
  1000 alpha "Z:${uni//\//\\}" "${size/4k/monitor}" "$layer" >plugin.log 2>&1 &
game=$!
await_log() {
  for i in {1..400}; do
    if grep -q "^$1" result.log 2>/dev/null; then return; fi
    if ! kill -0 "$game" 2>/dev/null; then
      echo "Test program exited while waiting for $1" >&2
      return 1
    fi
    sleep .05
  done
  echo "Timeout waiting for $1" >&2
  return 1
}
check_layer() {
  for i in {1..60}; do
    if niri msg -j layers | tee -a layers.log | jq -e --arg expected "$expected_layer" '
      [.[] | select(.namespace == "gogh-companion")] |
      length == 1 and .[0].layer == $expected and .[0].keyboard_interactivity == "None"
    ' >/dev/null && niri msg -j windows | jq -e 'all(.[]; .title != "Simulated Unity main")' >/dev/null; then
      return
    fi
    sleep .05
  done
  return 1
}
check_restored() {
  for i in {1..100}; do
    if niri msg -j layers | tee -a layers.log | jq -e 'all(.[]; .namespace != "gogh-companion")' >/dev/null &&
       niri msg -j windows | jq -e 'any(.[]; .title == "Simulated Unity main")' >/dev/null; then
      return
    fi
    sleep .03
  done
  return 1
}
colors=(red green)
speeds=(fast slow)
# Only a real layer without an explicit focus-loss override mirrors hover.
check_focus() {
  if [[ $layer == 1 && ${WAYLANDDRV_FOCUS_LOSS:-1} != 0 ]]; then
    await_log "focus $pass $1 $2"
    await_focus Background
  fi
}
for pass in 0 1; do
  if [[ -n ${GE_TEST_ROOM:-} ]]; then
    await_log "room $pass resized .* gap=0"
    roomid=$(niri msg -j windows | jq -er '.[] | select(.title=="Simulated Unity main") | .id')
    bgid=$(niri msg -j windows | jq -er '.[] | select(.title=="Background") | .id')
    niri msg action focus-window --id "$bgid"
    await_log "room $pass inactive .* gap=0"
    niri msg action focus-window --id "$roomid"
    await_log "room $pass refocused .* gap=0"
  fi
  for phase in 0 1; do
    await_log "ready $pass $phase"
    if [[ $layer == 0 ]]; then
      niri msg action focus-window --id "$(niri msg -j windows | jq -er '.[] | select(.title=="Simulated Unity main" and .is_floating) | .id')"
      await_focus 'Simulated Unity main'
    else
      check_layer
      await_focus Background
      if (( pass == 0 && phase == 0 )); then
        # Compare the same pixel before, during and after actual fullscreen.
        bgid=$(niri msg -j focused-window | jq -er 'select(.title == "Background") | .id')
        ./click 80 red sample
        niri msg action fullscreen-window --id "$bgid"
        sleep .35
        # A fixed-size Zenity dialog can have black margins in fullscreen.
        fullscreen_pixel=covered
        if [[ $expected_layer == Overlay ]]; then fullscreen_pixel=red; fi
        ./click 80 "$fullscreen_pixel" sample
        check_layer
        niri msg action fullscreen-window --id "$bgid"
        sleep .25
        ./click 80 red sample
        echo "$expected_layer fullscreen pixel test passed (red, $fullscreen_pixel, red)"
      fi
    fi
    sleep .15
    if (( phase == 0 )); then check_focus initial background; fi
    # Enter the visible region before leaving it. A confined pointer
    # would stay on the character instead of reaching the lower window.
    ./click "$((80 + 160 * phase))" "${colors[pass]}" hover
    if (( phase == 0 )); then
      await_log "menu ready $pass"
      check_focus avatar foreground
      ./click 80 "${colors[pass]}" menu
      await_log "menu entered $pass"
      check_focus menu foreground
      ./click 240 background hover
      await_log "menu closed $pass"
      check_focus closed background
      ./click 80 background menu
    else
      check_focus released foreground
    fi
    if (( pass == 1 )); then
      # The transparent notch is inside the bounding box of the character.
      ./click "$((80 + 160 * phase))" background notch
    fi
    ./click "$((240 - 160 * phase))" background
    await_focus Background
    if (( phase == 1 )); then check_focus released background; fi
    if (( pass == 1 && phase == 0 )); then
      niri msg action focus-workspace 2
      sleep .25
      if [[ $layer == 0 ]]; then
        niri msg action focus-workspace 1
        sleep .25
        await_focus Background
      else
        check_layer
        niri msg -j workspaces | jq -e 'any(.[]; .idx == 2 and .is_focused)' >/dev/null
      fi
    fi
    if (( phase == 0 )); then
      if [[ -n ${GE_TEST_HANDLE:-} && $pass == 1 ]]; then
        ./click 80 green hover
        await_log "handle ready"
        ./click 80 background gap
        ./click 80 green handle
        await_log "handle entered"
      else
        ./click 80 "${colors[pass]}" "${speeds[pass]}"
      fi
      if [[ $layer != 0 && $pass == 1 ]]; then
        ./click 240 green hover
        niri msg action focus-workspace 1
        sleep .25
        await_focus Background
      fi
    else
      ./click 240 "${colors[pass]}"
    fi
  done
  await_log "restored $pass"
  check_restored
  touch "result.log.mapped-$pass"
done
wait "$game"
unset game
cat result.log
cmp "$tool/files/lib/wine/x86_64-windows/dcomp.dll" "$work/prefix/pfx/drive_c/windows/system32/dcomp.dll"
cmp "$tool/files/lib/wine/dxvk/x86_64-windows/dxgi.dll" "$work/prefix/pfx/drive_c/windows/system32/dxgi.dll"
cmp "$tool/files/lib/wine/dxvk/x86_64-windows/d3d11.dll" "$work/prefix/pfx/drive_c/windows/system32/d3d11.dll"
grep -Fq 'winewayland.drv' steam-0.log
grep -Fq 'Layered overlay: compositeAlpha' gogh_d3d11.log
if [[ ${GOGH_WAYLAND_DAMAGE:-1} == 0 ]] && grep -Fq 'Gogh: incremental present hint' gogh_d3d11.log; then
  echo 'Unexpected incremental hint with GOGH_WAYLAND_DAMAGE=0' >&2
  exit 1
fi
if [[ ${GE_TEST_VSYNC:-0} == 1 ]]; then
  grep -Eq 'Present mode: +VK_PRESENT_MODE_FIFO_KHR' gogh_d3d11.log
  if grep -Eq '[Pp]resent mode: +VK_PRESENT_MODE_(IMMEDIATE|MAILBOX)' gogh_d3d11.log; then
    echo 'VSync test switched to an unsynchronized present interval' >&2
    exit 1
  fi
fi
if [[ -n ${GE_TEST_STALL:-} ]]; then
  grep -Fq "test: withholding first $GE_TEST_STALL attachment" steam-0.log
  grep -Eq 'wp_fifo_v1[#@][0-9]+\.wait_barrier' steam-0.log
  [[ $(grep -Fc 'Gogh: acquire stalled' gogh_d3d11.log) == 1 ]]
  echo 'FIFO recovered from an unmapped Wayland client'
elif grep -Fq 'Gogh: acquire stalled' gogh_d3d11.log; then
  echo 'Unexpected presentation recovery during normal operation' >&2
  exit 1
fi
if [[ ${GE_TEST_CPU_FALLBACK:-0} == 1 ]]; then
  # Exercise a tool assembled with GE's unmodified D3D11 presenter.
  grep -Fq '(CPU fallback)' gogh_dxgi.log
  if grep -Fq 'Gogh: incremental present hint' gogh_d3d11.log; then
    echo 'Unexpected incremental hint without the private presenter' >&2
    exit 1
  fi
elif ! grep -Fq '(GPU 8x8 mask)' gogh_dxgi.log ||
     grep -Eq 'CPU fallback|GPU alpha mask unavailable' gogh_dxgi.log; then
  echo 'Unexpected full alpha readback' >&2
  exit 1
fi
if [[ -n ${GE_TEST_MASK:-} ]]; then
  [[ $(grep -c '^mask .* OK' result.log) == 2 ]]
  grep -q '^two companion masks OK' result.log
  if [[ ${GOGH_WAYLAND_DAMAGE:-1} == 0 ]]; then
    grep -q '^all corners occupied' result.log
    grep -q '^menu closed 0' result.log
  fi
fi
# Use a WSI that forwards incremental presents or set GOGH_WAYLAND_DAMAGE=0.
if [[ -n ${GE_TEST_MASK:-} && ${GOGH_WAYLAND_DAMAGE:-1} != 0 && ${GE_TEST_CPU_FALLBACK:-0} != 1 ]]; then
  grep -Fq 'Gogh: incremental present hint' gogh_d3d11.log
  python3 - steam-0.log <<'PY'
import re, sys
log = open(sys.argv[1], errors="replace").read()
# Follow the actual layer and its Vulkan subsurface. The parent also
# receives damage on initial mapping and teardown, outside our interval.
layer = re.search(r'get_layer_surface\([^,]+, wl_surface[#@](\d+), .*"gogh-companion"', log)
if not layer:
    raise SystemExit("Missing companion parent")
parent = layer[1]
child = re.search(r'get_subsurface\([^,]+, wl_surface[#@](\d+), wl_surface[#@]' + parent + r'\)', log[layer.end():])
if not child:
    raise SystemExit("Missing companion presentation surface")
pattern = r'wl_surface[#@](\d+)\.damage_buffer\((\d+), (\d+), (\d+), (\d+)\)'
events = [m for m in re.finditer(pattern, log) if m[1] == child[1]]
boxes = [tuple(map(int, m.groups()[1:])) for m in events]

# The second companion moves right and up. Require the union of both
# positions for the transition and the smaller box once it disappears.
sequence = [(30, 254, 516, 180), (30, 254, 740, 180),
            (30, 254, 740, 84), (30, 254, 100, 84), (30, 54, 100, 132)]
indices = []
for box in sequence:
    try:
        indices.append(boxes.index(box, indices[-1] + 1 if indices else 0))
    except ValueError:
        raise SystemExit(f"Missing ordered companion damage {box}")
interval = log[events[indices[0]].start():events[indices[-1]].start()]
ops = re.findall(r'wl_surface[#@]' + parent + r'\.(\w+)\(', interval)
if any(op in ops for op in ('attach', 'damage', 'damage_buffer')):
    raise SystemExit("A hit region update repainted the companion parent")
commits = ' '.join(ops).split('commit')[:-1]
if sum('set_input_region' in batch for batch in commits) < 2:
    raise SystemExit("Missing parent input commits during companion motion")
print("Two companions: input commits without parent redraw passed")

# The 96x120 sprite starts at (32, 60). Round to groups of four
# 8x8 blocks, with two pixels of padding. The menu also draws an
# isolated alpha=1/255 pixel at (319, 239) outside the input region.
if (190, 54, 100, 132) not in boxes or (30, 54, 292, 188) not in boxes:
    raise SystemExit("Missing sprite or low-alpha menu pixel in Wayland damage")
if not any(y == 54 and h == 132 and 100 < w <= 260 for x,y,w,h in boxes):
    raise SystemExit("Drag did not damage the previous sprite position")
print("Wayland damage passed for sprite, faint menu pixel and drag")
PY
fi
# Focus alone cannot demonstrate click-through when the overlay never takes it.
[[ $(grep -Ec 'wl_pointer.*\.button\(.*, 272, 1\)' background.log) == 6 ]]
python3 - <<'PY'
import os
from pathlib import Path
log = Path("result.log").read_text().splitlines()
hits = [tuple(map(int, s.split()[1:])) for s in log if s.startswith("click ")]
expected = [(80,120), (240,120)] * 2
if os.environ.get("GE_TEST_HANDLE"):
    expected[2] = (80,24)
if len(hits) != 4 or any(abs(x-a)>2 or abs(y-b)>2 for (x,y),(a,b) in zip(hits,expected)):
    raise SystemExit(f"Expected {expected}, got {hits}")
releases = [s.split() for s in log if s.startswith("released ")]
if len(releases) != 2 or any(abs(int(x)-240)>2 or abs(int(y)-120)>2 or abs(int(cx)-240)>2
                             for _,x,y,_,cx in releases):
    raise SystemExit(f"Expected two complete drags to (240, 120), got {releases}")
PY
echo "Wayland hover menu, alpha input, dragging, pointer release, click-through, workspace switch and cleanup passed ($size, scale $scale, layer $layer)"
