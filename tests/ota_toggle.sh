#!/bin/sh
# ota_toggle.sh — 「OTA屏蔽与弹窗」4 个补丁开关的读写回归测试
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/preview/ota-toggle}"
mkdir -p "$OUT"
DISP=":${OTA_DISPLAY:-95}"
W=1180
H=1040
TMP="$(mktemp -d /tmp/pm-ota.XXXXXX)"
HOME_DIR="$TMP/home"; RUN_DIR="$TMP/run"
mkdir -p "$HOME_DIR" "$RUN_DIR"
PATCH_FILE="$TMP/libQtCarGUI.so.1.0.0.patch"
truncate -s 60000000 "$PATCH_FILE"
sethex() {
    python3 - "$PATCH_FILE" "$1" "$2" <<'HEXEOF'
import sys
p, off, hx = sys.argv[1], int(sys.argv[2]), sys.argv[3]
with open(p, 'r+b') as f:
    f.seek(off)
    f.write(bytes.fromhex(hx))
HEXEOF
}
gethex() { od -An -tx1 -j "$1" -N "${2:-4}" "$PATCH_FILE" | tr -d ' \n'; }
sethex 63828496 55534883
sethex 40050928 41564155
sethex 40703063 0f95c2
sethex 55241593 400f9fc6
sethex 44666000 41554154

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
export PATCHMANAGER_PATCH_FILE="$PATCH_FILE"
"$ROOT/bin/patchmanagerd" --home "$HOME_DIR" --run-dir "$RUN_DIR" >"$TMP/daemon.log" 2>&1 &
DAEMON_PID=$!
sleep 0.5
[ -S "$RUN_DIR/shell.sock" ] || { echo "FAIL: socket not created"; cat "$TMP/daemon.log"; exit 1; }
"$ROOT/bin/patchmanager-shell" --name WebApp.tesla.patchmanager --width $W --height $H \
    --socket "$RUN_DIR/shell.sock" >"$TMP/shell.log" 2>&1 &
SHELL_PID=$!
sleep 1.2

echo "== 切到侧栏「OTA屏蔽与弹窗」(100,530)"
xdotool mousemove 100 530 click 1
sleep 0.5
import -window root "$OUT/01-all-off.png"

i=0
for spec in "40050928 41564155 31c0c390 4 385" "40703063 0f95c2 31d290 3 557" "55241593 400f9fc6 31f69090 4 729" "44666000 41554154 c3909090 4 901"; do
    set -- $spec
    off=$1; orig=$2; patch=$3; len=$4; y=$5; i=$((i+1))
    [ "$(gethex "$off" "$len")" = "$orig" ] || { echo "FAIL: item $i initial"; exit 1; }
    xdotool mousemove 1088 "$y" click 1
    sleep 0.4
    got="$(gethex "$off" "$len")"
    echo "item $i on -> $got"
    [ "$got" = "$patch" ] || { echo "FAIL: item $i on -> $got"; cat "$TMP/daemon.log"; exit 1; }
done
sleep 0.8
import -window root "$OUT/02-all-on.png"

# 关闭第 1 项
xdotool mousemove 1088 385 click 1
sleep 0.4
[ "$(gethex 40050928 4)" = "41564155" ] || { echo "FAIL: item 1 off"; exit 1; }
import -window root "$OUT/03-first-off.png"

# 未知机器码场景：改 5a 为 deadbeef，刷新后开关置灰禁用，点击不写入
sethex 40703063 deadbeef
xdotool mousemove 1080 62 click 1
sleep 1.0
xdotool mousemove 1088 557 click 1
sleep 0.4
got="$(gethex 40703063 3)"
echo "unknown 5a after click -> $got"
[ "$got" = "deadbe" ] || { echo "FAIL: unknown 5a overwritten -> $got"; exit 1; }
import -window root "$OUT/04-unknown.png"
echo "OTA TOGGLE OK -> $OUT"
