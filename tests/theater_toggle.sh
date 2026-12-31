#!/bin/sh
# theater_toggle.sh — 「行车播放」3 个开关（01 剧场/视频/游戏放行 + 02 车鱼 + 03 行驶中允许游戏）的读写回归测试
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/preview/theater-toggle}"
mkdir -p "$OUT"
DISP=":${THEATER_DISPLAY:-93}"
W=1180
H=1040
TMP="$(mktemp -d /tmp/pm-theater.XXXXXX)"
HOME_DIR="$TMP/home"; RUN_DIR="$TMP/run"
mkdir -p "$HOME_DIR" "$RUN_DIR"
PATCH_FILE="$TMP/libQtCarGUI.so.1.0.0.patch"
CHROME_FILE="$TMP/ChromiumWebAppAdapter"
truncate -s 65000000 "$PATCH_FILE"
truncate -s 10000000 "$CHROME_FILE"
sethex() {
    python3 - "$PATCH_FILE" "$1" "$2" <<'HEXEOF'
import sys
p, off, hx = sys.argv[1], int(sys.argv[2]), sys.argv[3]
with open(p, 'r+b') as f:
    f.seek(off)
    f.write(bytes.fromhex(hx))
HEXEOF
}
gethex() { od -An -tx1 -j "$1" -N "$2" "$PATCH_FILE" | tr -d ' \n'; }
sethex2() {
    python3 - "$CHROME_FILE" "$1" "$2" <<'HEXEOF'
import sys
p, off, hx = sys.argv[1], int(sys.argv[2]), sys.argv[3]
with open(p, 'r+b') as f:
    f.seek(off)
    f.write(bytes.fromhex(hx))
HEXEOF
}
gethex2() { od -An -tx1 -j "$1" -N "$2" "$CHROME_FILE" | tr -d ' \n'; }

# 原 01~12：合并进第 01 项，全部位于 libQtCarGUI.so.1.0.0
SPECS='63841888 3 415653 b001c3
47276720 3 415455 b001c3
53520176 3 415653 b001c3
53520304 12 4156534883ec2864488b0425 b001c3909090909090909090
53520944 4 41545553 b001c390
53520432 4 41554154 b001c390
47330135 3 83e5fe 909090
47306592 2 4157 c390
45906416 8 0fb687de080000c3 b001c39090909090
63842880 12 4156534883ec2864488b0425 b001c3909090909090909090
53486321 4 40887728 c6472801
53487323 7 440a70284521ee 440fb670289090'
printf '%s\n' "$SPECS" | while read -r off len orig patch; do sethex "$off" "$orig"; done
sethex2 4843117 400f94c6
# 03 行驶中允许游戏：4 处（全部位于 libQtCarGUI.so.1.0.0）
SPECS3='42935152 6 55534883ec28 b801000000c3
46032176 6 55534883ec28 b801000000c3
41132617 6 0f84e0040000 909090909090
46058592 1 41 c3'
printf '%s\n' "$SPECS3" | while read -r off len orig patch; do sethex "$off" "$orig"; done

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
export PATCHMANAGER_CHROMIUM_PATCH_FILE="$CHROME_FILE"
"$ROOT/bin/patchmanagerd" --home "$HOME_DIR" --run-dir "$RUN_DIR" >"$TMP/daemon.log" 2>&1 &
DAEMON_PID=$!
sleep 0.5
[ -S "$RUN_DIR/shell.sock" ] || { echo "FAIL: socket not created"; cat "$TMP/daemon.log"; exit 1; }
"$ROOT/bin/patchmanager-shell" --name WebApp.tesla.patchmanager --width $W --height $H \
    --socket "$RUN_DIR/shell.sock" >"$TMP/shell.log" 2>&1 &
SHELL_PID=$!
sleep 1.2

check_all() {
    want="$1"
    i=0
    printf '%s\n' "$SPECS" | while read -r off len orig patch; do
        i=$((i+1))
        if [ "$want" = on ]; then exp="$patch"; else exp="$orig"; fi
        got="$(gethex "$off" "$len")"
        [ "$got" = "$exp" ] || { echo "FAIL: merged item 01 site $i expected $exp got $got"; exit 1; }
    done
}
check_all3() {
    want="$1"
    i=0
    printf '%s\n' "$SPECS3" | while read -r off len orig patch; do
        i=$((i+1))
        if [ "$want" = on ]; then exp="$patch"; else exp="$orig"; fi
        got="$(gethex "$off" "$len")"
        [ "$got" = "$exp" ] || { echo "FAIL: item 03 site $i expected $exp got $got"; exit 1; }
    done
}

echo "== 切到侧栏「行车播放」(100,260)"
xdotool mousemove 100 260 click 1
sleep 0.6
check_all off
check_all3 off
import -window root "$OUT/01-all-off.png"

echo "== 点击第 01 行开关（一次写入 12 处）"
xdotool mousemove 1088 467 click 1
sleep 0.6
check_all on
check_all3 off
echo "01 merged on -> all 12 sites patched"
import -window root "$OUT/02-item01-on.png"

echo "== 再点第 01 行关回原厂（12 处全部恢复）"
xdotool mousemove 1088 467 click 1
sleep 0.6
check_all off
check_all3 off
echo "01 merged off -> all 12 sites restored"

echo "== 第 02 行车鱼行车播放单独写入/恢复（ChromiumWebAppAdapter）"
xdotool mousemove 1088 639 click 1
sleep 0.5
[ "$(gethex2 4843117 4)" = "40b60190" ] || { echo "FAIL: item 02 on -> $(gethex2 4843117 4)"; exit 1; }
[ "$(gethex 4843117 4)" != "40b60190" ] || { echo "FAIL: item 02 wrote to GUI file"; exit 1; }
xdotool mousemove 1088 639 click 1
sleep 0.5
[ "$(gethex2 4843117 4)" = "400f94c6" ] || { echo "FAIL: item 02 off"; exit 1; }

echo "== 第 03 行驶中允许游戏单独写入/恢复（4 处 GUI 补丁）"
xdotool mousemove 1088 811 click 1
sleep 0.6
check_all3 on
check_all off
[ "$(gethex2 4843117 4)" = "400f94c6" ] || { echo "FAIL: item 03 changed ChromiumWebAppAdapter"; exit 1; }
import -window root "$OUT/04-item03-on.png"
xdotool mousemove 1088 811 click 1
sleep 0.6
check_all3 off
check_all off
echo "03 driving game allow -> 4 sites toggled independently and restored"

echo "== 未知/不一致机器码场景：第 2 处改成 deadbe，刷新后第 01 项置灰禁用，点击不写入"
sethex 47276720 deadbe
xdotool mousemove 1080 62 click 1
sleep 1.0
xdotool mousemove 1088 467 click 1
sleep 0.5
got="$(gethex 47276720 3)"
echo "unknown site after click -> $got"
[ "$got" = "deadbe" ] || { echo "FAIL: unknown site overwritten -> $got"; exit 1; }
[ "$(gethex 63841888 3)" = "415653" ] || { echo "FAIL: other site written while disabled"; exit 1; }
import -window root "$OUT/03-unknown.png"
echo "THEATER TOGGLE OK -> $OUT"
