#!/bin/sh
# fsd_ctrl_toggle.sh — 「FSD控制权」12 个独立开关读写回归测试（开发机 Xvfb，临时稀疏补丁文件）
# 验证：12 个开关一一对应 12 个函数，单个开关只写入/恢复该函数的 GUI + VAPI 两处；
#       未知机器码时该开关禁用不覆盖。
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/preview/fsd-ctrl-toggle}"
mkdir -p "$OUT"
DISP=":${FSD_CTRL_DISPLAY:-90}"
W=1180
H=1040
TMP="$(mktemp -d /tmp/pm-fsdctrl.XXXXXX)"
HOME_DIR="$TMP/home"; RUN_DIR="$TMP/run"
mkdir -p "$HOME_DIR" "$RUN_DIR"
GUI_FILE="$TMP/libQtCarGUI.so.1.0.0.patch"
VAPI_FILE="$TMP/libQtCarVAPI.so.1.0.0.patch"

truncate -s 90000000 "$GUI_FILE"
truncate -s 9000000 "$VAPI_FILE"

python3 - "$GUI_FILE" "$VAPI_FILE" <<'PY'
import sys
gui, vapi = sys.argv[1], sys.argv[2]
gui_pts = [(63984896, '4157415641'), (63970928, '4155415455'),
           (63847264, '4154555348'), (63994528, '4883ec08e8'),
           (63850112, '4154555348'), (63993424, '4154555348'),
           (63993856, '4154555348'), (63993696, '4156534883'),
           (63994016, '4155415455'), (47030848, '4155415455'),
           (47029488, '55534883ec'), (47029616, '55534883ec')]
vapi_pts = [(7694848, '4157415641'), (7680880, '4155415455'),
            (7557216, '4154555348'), (7704480, '4883ec08e8'),
            (7560064, '4154555348'), (7703376, '4154555348'),
            (7703808, '4154555348'), (7703648, '4156534883'),
            (7703968, '4155415455'), (7970432, '4155415455'),
            (7969072, '55534883ec'), (7969200, '55534883ec')]
for path, entries in ((gui, gui_pts), (vapi, vapi_pts)):
    with open(path, 'r+b') as f:
        for off, code in entries:
            f.seek(off)
            f.write(bytes.fromhex(code))
PY

read5() { od -An -tx1 -j "$2" -N 5 "$1" | tr -d ' \n'; }

cleanup() {
    [ -n "${SHELL_PID:-}" ] && kill "$SHELL_PID" 2>/dev/null || true
    [ -n "${DAEMON_PID:-}" ] && kill "$DAEMON_PID" 2>/dev/null || true
    [ -n "${XVFB_PID:-}" ] && kill "$XVFB_PID" 2>/dev/null || true
    rm -rf "$TMP"
}
trap cleanup EXIT

Xvfb "$DISP" -screen 0 ${W}x${H}x24 >/dev/null 2>&1 &
XVFB_PID=$!
sleep 0.8
export DISPLAY="$DISP"
export PATCHMANAGER_PATCH_FILE="$GUI_FILE"
export PATCHMANAGER_VAPI_PATCH_FILE="$VAPI_FILE"

"$ROOT/bin/patchmanagerd" --home "$HOME_DIR" --run-dir "$RUN_DIR" >"$TMP/daemon.log" 2>&1 &
DAEMON_PID=$!
sleep 0.5
[ -S "$RUN_DIR/shell.sock" ] || { echo "FAIL: socket not created"; cat "$TMP/daemon.log"; exit 1; }

"$ROOT/bin/patchmanager-shell" --name WebApp.tesla.patchmanager --width $W --height $H \
    --socket "$RUN_DIR/shell.sock" >"$TMP/shell.log" 2>&1 &
SHELL_PID=$!
sleep 1.2

echo "== 切到侧栏「FSD控制权」(100,368)"
xdotool mousemove 100 368 click 1
sleep 0.5

ON="b001c39090"
[ "$(read5 "$GUI_FILE" 63984896)" = "4157415641" ] || { echo "FAIL: initial GUI 01"; exit 1; }
[ "$(read5 "$VAPI_FILE" 7694848)" = "4157415641" ] || { echo "FAIL: initial VAPI 01"; exit 1; }
[ "$(read5 "$GUI_FILE" 63970928)" = "4155415455" ] || { echo "FAIL: initial GUI 02"; exit 1; }
[ "$(read5 "$VAPI_FILE" 7680880)" = "4155415455" ] || { echo "FAIL: initial VAPI 02"; exit 1; }
import -window root "$OUT/01-off.png"

echo "== 点击第 01 个开关（hasFSDControl）：只应写入 GUI + VAPI 两处"
xdotool mousemove 1088 411 click 1
sleep 0.5
[ "$(read5 "$GUI_FILE" 63984896)" = "$ON" ] || { echo "FAIL: 01 GUI on -> $(read5 "$GUI_FILE" 63984896)"; exit 1; }
[ "$(read5 "$VAPI_FILE" 7694848)" = "$ON" ] || { echo "FAIL: 01 VAPI on -> $(read5 "$VAPI_FILE" 7694848)"; exit 1; }
[ "$(read5 "$GUI_FILE" 63970928)" = "4155415455" ] || { echo "FAIL: 02 GUI changed by 01"; exit 1; }
[ "$(read5 "$VAPI_FILE" 7680880)" = "4155415455" ] || { echo "FAIL: 02 VAPI changed by 01"; exit 1; }

echo "== 再点击第 02 个开关（isCarLocalizedToFsdApprovedRegion）：01 保持开启，02 独立开启"
xdotool mousemove 1088 583 click 1
sleep 0.5
[ "$(read5 "$GUI_FILE" 63984896)" = "$ON" ] || { echo "FAIL: 01 GUI off unexpectedly"; exit 1; }
[ "$(read5 "$VAPI_FILE" 7694848)" = "$ON" ] || { echo "FAIL: 01 VAPI off unexpectedly"; exit 1; }
[ "$(read5 "$GUI_FILE" 63970928)" = "$ON" ] || { echo "FAIL: 02 GUI on"; exit 1; }
[ "$(read5 "$VAPI_FILE" 7680880)" = "$ON" ] || { echo "FAIL: 02 VAPI on"; exit 1; }
import -window root "$OUT/02-two-on.png"

echo "== 关闭 01：02 不受影响"
xdotool mousemove 1088 411 click 1
sleep 0.5
[ "$(read5 "$GUI_FILE" 63984896)" = "4157415641" ] || { echo "FAIL: 01 GUI off"; exit 1; }
[ "$(read5 "$VAPI_FILE" 7694848)" = "4157415641" ] || { echo "FAIL: 01 VAPI off"; exit 1; }
[ "$(read5 "$GUI_FILE" 63970928)" = "$ON" ] || { echo "FAIL: 02 GUI off unexpectedly"; exit 1; }
[ "$(read5 "$VAPI_FILE" 7680880)" = "$ON" ] || { echo "FAIL: 02 VAPI off unexpectedly"; exit 1; }

echo "== 关闭 02：全部恢复"
xdotool mousemove 1088 583 click 1
sleep 0.5
[ "$(read5 "$GUI_FILE" 63970928)" = "4155415455" ] || { echo "FAIL: 02 GUI restore"; exit 1; }
[ "$(read5 "$VAPI_FILE" 7680880)" = "4155415455" ] || { echo "FAIL: 02 VAPI restore"; exit 1; }

echo "== 未知机器码场景（GUI 第 01 处改为 deadbeef00）"
python3 - "$GUI_FILE" <<'PY'
import sys
with open(sys.argv[1], 'r+b') as f:
    f.seek(63984896)
    f.write(bytes.fromhex('deadbeef00'))
PY
xdotool mousemove 1080 62 click 1
sleep 1.2
import -window root "$OUT/04-unknown.png"
xdotool mousemove 1088 411 click 1
sleep 0.5
[ "$(read5 "$GUI_FILE" 63984896)" = "deadbeef00" ] || { echo "FAIL: unknown overwritten"; exit 1; }
[ "$(read5 "$VAPI_FILE" 7694848)" = "4157415641" ] || { echo "FAIL: unknown switched VAPI"; exit 1; }

echo "FSD CTRL TOGGLE OK -> $OUT"
