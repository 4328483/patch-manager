#!/bin/sh
# touch_smoke.sh — 验证守护进程读取虚拟触摸 evdev 设备（touch-<窗口名>）的解析与点击逻辑。
# 开发机用：用 FIFO 代替 /dev/input 设备，通过 --touch-dev 喂标准的 struct input_event 事件。
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/preview/touch-smoke}"
mkdir -p "$OUT"
DISP=":${TOUCH_SMOKE_DISPLAY:-98}"
W=1180
H=1040
TMP="$(mktemp -d /tmp/pm-touch.XXXXXX)"
HOME_DIR="$TMP/home"; RUN_DIR="$TMP/run"
mkdir -p "$HOME_DIR" "$RUN_DIR"
FIFO="$TMP/fake.touch"
mkfifo "$FIFO"

cleanup() {
    [ -n "${SHELL_PID:-}" ] && kill "$SHELL_PID" 2>/dev/null || true
    [ -n "${DAEMON_PID:-}" ] && kill "$DAEMON_PID" 2>/dev/null || true
    [ -n "${XVFB_PID:-}" ] && kill "$XVFB_PID" 2>/dev/null || true
    exec 9>&- 2>/dev/null || true
    rm -rf "$TMP"
}
trap cleanup EXIT

Xvfb "$DISP" -screen 0 ${W}x${H}x24 >/dev/null 2>&1 &
XVFB_PID=$!
sleep 0.8
export DISPLAY="$DISP"

"$ROOT/bin/patchmanagerd" --home "$HOME_DIR" --run-dir "$RUN_DIR" --touch-dev "$FIFO" >"$TMP/daemon.log" 2>&1 &
DAEMON_PID=$!
sleep 0.5
[ -S "$RUN_DIR/shell.sock" ] || { echo "FAIL: socket not created"; cat "$TMP/daemon.log"; exit 1; }
exec 9>"$FIFO"

"$ROOT/bin/patchmanager-shell" --name WebApp.tesla.patchmanager --width $W --height $H \
    --socket "$RUN_DIR/shell.sock" >"$TMP/shell.log" 2>&1 &
SHELL_PID=$!
sleep 1.2

grep -q "touch device .*opened" "$TMP/daemon.log" || { echo "FAIL: touch device not opened"; cat "$TMP/daemon.log"; exit 1; }
import -window root "$OUT/01-before.png"
BEFORE=$(md5sum "$OUT/01-before.png" | awk '{print $1}')

# 按 MT 协议 B + BTN_TOUCH 发一次点击（坐标是窗口坐标 0..1179/0..1039）
tap() {
    python3 - "$FIFO" "$1" "$2" <<'PY'
import struct, sys
path, x, y = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
SYN_REPORT = 0
BTN_TOUCH = 330
ABS_MT_POSITION_X, ABS_MT_POSITION_Y, ABS_MT_TRACKING_ID = 53, 54, 57
ev = lambda t, c, v: struct.pack('qqHHi', 0, 0, t, c, v)
data = b''.join([
    ev(EV_ABS, ABS_MT_TRACKING_ID, 1),
    ev(EV_ABS, ABS_MT_POSITION_X, x),
    ev(EV_ABS, ABS_MT_POSITION_Y, y),
    ev(EV_KEY, BTN_TOUCH, 1),
    ev(EV_SYN, SYN_REPORT, 0),
    ev(EV_ABS, ABS_MT_TRACKING_ID, -1),
    ev(EV_KEY, BTN_TOUCH, 0),
    ev(EV_SYN, SYN_REPORT, 0),
])
with open(path, 'wb', buffering=0) as f:
    f.write(data)
PY
    sleep 0.5
}

echo "== 触摸点击侧栏「个性功能」(100,206)"
tap 100 206
echo "== 触摸点击侧栏「行车播放」(100,260)"
tap 100 260
import -window root "$OUT/02-after-page-click.png"
AFTER=$(md5sum "$OUT/02-after-page-click.png" | awk '{print $1}')
[ "$BEFORE" != "$AFTER" ] || { echo "FAIL: page did not change after touch taps"; cat "$TMP/daemon.log"; exit 1; }

echo "== 触摸点击「收起侧栏」(34,93)"
tap 34 93
cat "$HOME_DIR/sidebar.collapsed" | grep -q '^1$' || { echo "FAIL: sidebar.collapsed not written"; cat "$TMP/daemon.log"; exit 1; }
import -window root "$OUT/03-collapsed.png"
echo "TOUCH SMOKE OK -> $OUT"
cat "$TMP/daemon.log"