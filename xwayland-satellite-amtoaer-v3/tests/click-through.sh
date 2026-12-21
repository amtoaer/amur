#!/usr/bin/env bash
# Run under dbus-run-session. Both executable paths must be explicit.
set -euo pipefail
niri=$(realpath "${1:?expected niri binary}")
sat=$(realpath "${2:?expected xwayland-satellite binary}")
test -x "$niri" && test -x "$sat"
tests=$(dirname "$(realpath "$0")")
work=$(mktemp -d /tmp/shape-check.XXXXXXXX)
echo "Test directory $work"
cd "$work"
unset DISPLAY WAYLAND_DISPLAY WAYLAND_SOCKET NIRI_SOCKET XDG_SESSION_ID XDG_ACTIVATION_TOKEN
export HOME="$work" XDG_RUNTIME_DIR="$work" XDG_SESSION_TYPE=x11
export XDG_CONFIG_HOME="$work/.config" XDG_CACHE_HOME="$work/.cache" XDG_DATA_HOME="$work/.local/share"
export LIBGL_ALWAYS_SOFTWARE=1 WINIT_UNIX_BACKEND=x11
export PROBE_TOKEN="shape-probe-$(mcookie)"
cc -O2 "$tests/probe.c" -o probe -lX11 -lXtst -lXext

# Two private X servers with different cookies. Only the outer one gets clicks.
python3 - <<'PY'
from pathlib import Path
from secrets import token_bytes
def field(data):
    return len(data).to_bytes(2, 'big') + data
for name in ('outer', 'inner'):
    Path(name+'.auth').write_bytes(b'\xff\xff'+field(b'')*2+field(b'MIT-MAGIC-COOKIE-1')+field(token_bytes(16)))
PY

run_case() (
  set -e
  cd "$work"
  echo "scale=$1"
  sed "s/SCALETEST/$1/" "$tests/desktop.kdl.in" > nested.kdl
  export XAUTHORITY="$work/outer.auth" OUTER_AUTH="$work/outer.auth"
  Xvfb -auth "$XAUTHORITY" -displayfd 3 -screen 0 1500x960x24 -nolisten tcp -noreset 3>"display-$1" 2>xvfb.log &
  xpid=$!
  cleanup() {
    if [[ -n ${sat_pid:-} ]]; then kill -- "-$sat_pid" 2>/dev/null || true; fi
    for pid in "${fg:-}" "${bg:-}" "${niri_pid:-}" "$xpid"; do
      if [[ -n $pid ]]; then kill "$pid" 2>/dev/null || true; fi
    done
    wait || true
  }
  trap cleanup EXIT
  for i in {1..100}; do [[ -s display-$1 ]] && break; sleep .05; done
  read -r id < "display-$1"
  [[ $id =~ ^[0-9]+$ ]]
  kill -0 "$xpid"
  export DISPLAY=":$id" OUTER_DISPLAY=":$id"
  ./probe mark
  "$niri" -c "$work/nested.kdl" >"niri-$1.log" 2>&1 &
  niri_pid=$!
  for i in {1..120}; do
    socket=$(find "$work" -type s -name "niri.*.$niri_pid.sock" -print -quit)
    [[ -n $socket ]] && break
    sleep .05
  done
  [[ -S $socket ]]
  export NIRI_SOCKET="$socket"
  socket=${socket##*/niri.}
  export WAYLAND_DISPLAY="${socket%.$niri_pid.sock}"
  [[ -S $work/$WAYLAND_DISPLAY ]]
  export XAUTHORITY="$work/inner.auth"
  RUST_LOG=info WAYLAND_DEBUG=client setsid "$sat" -auth "$XAUTHORITY" -nolisten tcp >"sat-$1.log" 2>&1 &
  sat_pid=$!
  for i in {1..120}; do
    inner=$(sed -n 's/.*Connected to Xwayland on \(:[0-9]*\).*/\1/p' "sat-$1.log")
    [[ -n $inner ]] && break
    sleep .05
  done
  [[ $inner =~ ^:[0-9]+$ && $inner != "$OUTER_DISPLAY" ]]
  export DISPLAY="$inner"
  ./probe bg >"bg-$1.log" &
  bg=$!
  sleep .4
  ./probe gogh >"fg-$1.log" &
  fg=$!
  sleep 1
  kill -0 "$xpid" "$niri_pid" "$sat_pid" "$fg" "$bg"
  ./probe click
  sleep .15
  grep -h '^button ' "fg-$1.log" "bg-$1.log" || true
  python3 - "$1" <<'PY'
import sys
from pathlib import Path
for layer, expected in [('fg', [(400, 288), (410, 290)]), ('bg', [(64, 76), (640, 461)])]:
    lines = Path(f'{layer}-{sys.argv[1]}.log').read_text().splitlines()
    actual = [tuple(map(int, s.split()[-1].split(','))) for s in lines if s.startswith('button ')]
    if len(actual) != 2 or any(abs(a-b)>2 for p,q in zip(actual,expected) for a,b in zip(p,q)):
        raise SystemExit(f'{layer} expected {expected}, got {actual}')
PY
)
run_case 1.6
run_case 1.0
echo 'Both input masks passed'
