#!/bin/sh
# tls_toggle.sh — 「红绿灯和停车标志」P07 9 个补丁开关的读写回归测试（GUI 4 项 + VAPI 5 项）
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/preview/tls-toggle}"
mkdir -p "$OUT"
DISP=":${TLS_DISPLAY:-92}"
W=1180
H=2200
TMP="$(mktemp -d /tmp/pm-tls.XXXXXX)"
HOME_DIR="$TMP/home"; RUN_DIR="$TMP/run"
mkdir -p "$HOME_DIR" "$RUN_DIR"
GUI_FILE="$TMP/libQtCarGUI.so.1.0.0.patch"
VAPI_FILE="$TMP/libQtCarVAPI.so.1.0.0.patch"
truncate -s 70000000 "$GUI_FILE"
truncate -s 66000000 "$VAPI_FILE"
sethex_gui() {
    python3 - "$GUI_FILE" "$1" "$2" <<'HEXEOF'
import sys
p, off, hx = sys.argv[1], int(sys.argv[2]), sys.argv[3]
with open(p, 'r+b') as f:
    f.seek(off); f.write(bytes.fromhex(hx))
HEXEOF
}
sethex_vapi() {
    python3 - "$VAPI_FILE" "$1" "$2" <<'HEXEOF'
import sys
p, off, hx = sys.argv[1], int(sys.argv[2]), sys.argv[3]
with open(p, 'r+b') as f:
    f.seek(off); f.write(bytes.fromhex(hx))
HEXEOF
}
gethex_gui() { od -An -tx1 -j "$1" -N "$2" "$GUI_FILE" | tr -d ' \n'; }
gethex_vapi() { od -An -tx1 -j "$1" -N "$2" "$VAPI_FILE" | tr -d ' \n'; }

# offset len orig applied
GUI_SPECS='63987968 6 55534883ec28 b001c3909090
63988320 4 4883ec08 b001c390
63957536 4 4883ec08 b001c390
63855664 6 55534883ec28 b001c3909090'
VAPI_SPECS='7565216 8 415455534883ec20 b001c39090909090
7697920 6 55534883ec28 b001c3909090
7565616 6 55534883ec28 b001c3909090
7667488 4 4883ec08 b001c390
7698272 4 4883ec08 b001c390'
printf '%s\n' "$GUI_SPECS" | while read -r off len orig patch; do sethex_gui "$off" "$orig"; done
printf '%s\n' "$VAPI_SPECS" | while read -r off len orig patch; do sethex_vapi "$off" "$orig"; done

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

echo "== 切到侧栏「红绿灯和停车标志」(100,476)"
xdotool mousemove 100 476 click 1
sleep 0.6
import -window root "$OUT/01-all-off.png"
ROW_H=172; GROUP_H=44; GUI_Y0=$((411 + GROUP_H)); VAPI_Y0=$((GUI_Y0 + 4 * ROW_H + GROUP_H))

i=0
while read -r off len orig patch; do
    y=$((GUI_Y0 + i * ROW_H)); i=$((i+1))
    got0="$(gethex_gui "$off" "$len")"
    [ "$got0" = "$orig" ] || { echo "FAIL: GUI item $i initial $got0"; exit 1; }
    xdotool mousemove 1088 "$y" click 1
    sleep 0.4
    got="$(gethex_gui "$off" "$len")"
    echo "GUI item $i on -> $got"
    [ "$got" = "$patch" ] || { echo "FAIL: GUI item $i on -> $got"; cat "$TMP/daemon.log"; exit 1; }
done <<EOF
$GUI_SPECS
EOF
j=0
while read -r off len orig patch; do
    y=$((VAPI_Y0 + j * ROW_H)); j=$((j+1))
    got0="$(gethex_vapi "$off" "$len")"
    [ "$got0" = "$orig" ] || { echo "FAIL: VAPI item $j initial $got0"; exit 1; }
    xdotool mousemove 1088 "$y" click 1
    sleep 0.4
    got="$(gethex_vapi "$off" "$len")"
    echo "VAPI item $j on -> $got"
    [ "$got" = "$patch" ] || { echo "FAIL: VAPI item $j on -> $got"; cat "$TMP/daemon.log"; exit 1; }
done <<EOF
$VAPI_SPECS
EOF
sleep 0.8
import -window root "$OUT/02-all-on.png"

echo "== 关闭第 1 项（01 -> GUI）"
xdotool mousemove 1088 "$GUI_Y0" click 1; sleep 0.4
[ "$(gethex_gui 63987968 6)" = "55534883ec28" ] || { echo "FAIL: item 24 off"; exit 1; }

echo "== 关闭第 5 项（05 -> VAPI）"
xdotool mousemove 1088 "$VAPI_Y0" click 1; sleep 0.4
[ "$(gethex_vapi 7565216 8)" = "415455534883ec20" ] || { echo "FAIL: item 28 off"; exit 1; }
import -window root "$OUT/03-some-off.png"

echo "== 未知机器码场景（第 2 行 GUI 改成 deadbeef）"
sethex_gui 63988320 deadbeef
xdotool mousemove 1080 62 click 1
sleep 1.0
xdotool mousemove 1088 $((GUI_Y0 + ROW_H)) click 1
sleep 0.5
got="$(gethex_gui 63988320 4)"
echo "unknown 02 after click -> $got"
[ "$got" = "deadbeef" ] || { echo "FAIL: unknown 02 overwritten -> $got"; exit 1; }
import -window root "$OUT/04-unknown.png"
echo "TLS TOGGLE OK -> $OUT"
