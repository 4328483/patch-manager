#!/bin/sh
# personal_toggle.sh — 「个性功能」6 个补丁开关的读写回归测试（开发机 Xvfb，用临时稀疏补丁文件）
# 验证：
#   第 1 行 副驾驶出风口关闭 @63931344 e92ba860fe -> b001c39090
#   第 2 行 车辆欢迎动画 @63828496 55534883 -> b001c390
#   第 3 行 前雾灯开关许可 @63836032 41564155 -> b001c390
#   第 4 行 前雾灯按钮显示 @66641608 0f84a2010000 -> 909090909090
#   第 5 行 前雾灯车型检测 @63835616 55534883 -> b001c390
#   第 6 行 个性喇叭（8 处）：
#     48190834/48190971/48190993/48191269/48192264/48192517/48157664 5 字节 -> b001909090
#     48157650 2 字节 756c -> 9090
#   各自写入/恢复，未知值禁用不写文件；截图保存在 preview/welcome-toggle/
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/preview/welcome-toggle}"
mkdir -p "$OUT"
DISP=":${TOGGLE_DISPLAY:-96}"
W=1180
H=1040
TMP="$(mktemp -d /tmp/pm-toggle.XXXXXX)"
HOME_DIR="$TMP/home"; RUN_DIR="$TMP/run"
mkdir -p "$HOME_DIR" "$RUN_DIR"
PATCH_FILE="$TMP/libQtCarGUI.so.1.0.0.patch"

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

# 60MB 稀疏样例文件：写入原厂机器码
truncate -s 70000000 "$PATCH_FILE"
printf '\125\123\110\203' | dd of="$PATCH_FILE" bs=1 seek=63828496 conv=notrunc 2>/dev/null
printf '\351\053\250\140\376' | dd of="$PATCH_FILE" bs=1 seek=63931344 conv=notrunc 2>/dev/null
# 前雾灯 3 个开关的原厂机器码
printf '\101\126\101\125' | dd of="$PATCH_FILE" bs=1 seek=63836032 conv=notrunc 2>/dev/null
printf '\017\204\242\001\000\000' | dd of="$PATCH_FILE" bs=1 seek=66641608 conv=notrunc 2>/dev/null
printf '\125\123\110\203' | dd of="$PATCH_FILE" bs=1 seek=63835616 conv=notrunc 2>/dev/null
# 个性喇叭 8 处原厂机器码
sethex 48190834 e8690956ff
sethex 48190971 e8e00856ff
sethex 48190993 e8ca0856ff
sethex 48191269 e8b60756ff
sethex 48192264 e8d30356ff
sethex 48192517 e8d61456ff
sethex 48157650 756c
sethex 48157664 e8fb8a56ff

check_horn_on() {
    for spec in \
      "48190834 5 b001909090" "48190971 5 b001909090" \
      "48190993 5 b001909090" "48191269 5 b001909090" \
      "48192264 5 b001909090" "48192517 5 b001909090" \
      "48157650 2 9090" "48157664 5 b001909090"; do
        set -- $spec
        got="$(gethex "$1" "$2")"
        [ "$got" = "$3" ] || { echo "FAIL: horn on @$1 -> $got"; exit 1; }
    done
}
check_horn_off() {
    for spec in \
      "48190834 5 e8690956ff" "48190971 5 e8e00856ff" \
      "48190993 5 e8ca0856ff" "48191269 5 e8b60756ff" \
      "48192264 5 e8d30356ff" "48192517 5 e8d61456ff" \
      "48157650 2 756c" "48157664 5 e8fb8a56ff"; do
        set -- $spec
        got="$(gethex "$1" "$2")"
        [ "$got" = "$3" ] || { echo "FAIL: horn off @$1 -> $got"; exit 1; }
    done
}

code()   { od -An -tx1 -j 63828496 -N 4 "$PATCH_FILE" | tr -d ' \n'; }
code1()  { od -An -tx1 -j 63931344 -N 5 "$PATCH_FILE" | tr -d ' \n'; }
code3a() { od -An -tx1 -j 63836032 -N 4 "$PATCH_FILE" | tr -d ' \n'; }
code3b() { od -An -tx1 -j 66641608 -N 6 "$PATCH_FILE" | tr -d ' \n'; }
code3c() { od -An -tx1 -j 63835616 -N 4 "$PATCH_FILE" | tr -d ' \n'; }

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

echo "== 切到侧栏「个性功能」(100,206)"
xdotool mousemove 100 206 click 1
sleep 0.5

echo "初始机器码: $(code1) / $(code) / $(code3a) / $(code3b) / $(code3c)"
[ "$(code1)" = "e92ba860fe" ] || { echo "FAIL: initial code 1"; exit 1; }
[ "$(code)" = "55534883" ] || { echo "FAIL: initial code 2"; exit 1; }
[ "$(code3a)" = "41564155" ] || { echo "FAIL: initial code 3a"; exit 1; }
[ "$(code3b)" = "0f84a2010000" ] || { echo "FAIL: initial code 3b"; exit 1; }
[ "$(code3c)" = "55534883" ] || { echo "FAIL: initial code 3c"; exit 1; }
import -window root "$OUT/01-off.png"

echo "== 第 1 行开关打开（副驾驶出风口关闭）"
xdotool mousemove 1088 385 click 1
sleep 0.5
C1="$(code1)"
echo "打开后机器码: $C1 / $(code)"
[ "$C1" = "b001c39090" ] || { echo "FAIL: toggle 1 on -> $C1"; cat "$TMP/daemon.log"; exit 1; }
[ "$(code)" = "55534883" ] || { echo "FAIL: item 2 changed unexpectedly"; exit 1; }
import -window root "$OUT/02-on.png"

echo "== 第 2 行开关打开（车辆欢迎动画）"
xdotool mousemove 1088 557 click 1
sleep 0.5
C2="$(code)"
echo "打开后机器码: $C1 / $C2"
[ "$C2" = "b001c390" ] || { echo "FAIL: toggle 2 on -> $C2"; cat "$TMP/daemon.log"; exit 1; }
[ "$(code1)" = "b001c39090" ] || { echo "FAIL: item 1 changed unexpectedly"; exit 1; }
import -window root "$OUT/03-both-on.png"

echo "== 第 3 行开关打开（前雾灯开关许可）"
xdotool mousemove 1088 729 click 1
sleep 0.5
[ "$(code3a)" = "b001c390" ] || { echo "FAIL: toggle 3 on -> $(code3a)"; exit 1; }
[ "$(code3b)" = "0f84a2010000" ] || { echo "FAIL: fog button display changed unexpectedly"; exit 1; }
[ "$(code3c)" = "55534883" ] || { echo "FAIL: fog detection changed unexpectedly"; exit 1; }
import -window root "$OUT/03b-fog-allowed-on.png"

echo "== 第 4 行开关打开（前雾灯按钮显示）"
xdotool mousemove 1088 901 click 1
sleep 0.5
[ "$(code3b)" = "909090909090" ] || { echo "FAIL: toggle 4 on -> $(code3b)"; exit 1; }
[ "$(code3a)" = "b001c390" ] || { echo "FAIL: fog allowed changed unexpectedly"; exit 1; }
[ "$(code3c)" = "55534883" ] || { echo "FAIL: fog detection changed unexpectedly"; exit 1; }

echo "== 向下滚动到底，打开第 5 行（前雾灯车型检测）与第 6 行（个性喇叭）"
for i in 1 2 3 4 5 6 7 8; do xdotool mousemove 800 600 click 5; sleep 0.25; done
xdotool mousemove 1088 660 click 1
sleep 0.5
[ "$(code3c)" = "b001c390" ] || { echo "FAIL: toggle 5 on -> $(code3c)"; exit 1; }
[ "$(code3a)" = "b001c390" ] || { echo "FAIL: fog allowed changed unexpectedly"; exit 1; }
[ "$(code3b)" = "909090909090" ] || { echo "FAIL: fog button display changed unexpectedly"; exit 1; }
xdotool mousemove 1088 832 click 1
sleep 0.6
check_horn_on
import -window root "$OUT/03c-all-on.png"

echo "== 再各点一下关闭"
xdotool mousemove 1088 832 click 1
sleep 0.6
check_horn_off
xdotool mousemove 1088 660 click 1
sleep 0.4
[ "$(code3c)" = "55534883" ] || { echo "FAIL: toggle 5 off"; exit 1; }
[ "$(code3a)" = "b001c390" ] || { echo "FAIL: fog allowed changed unexpectedly"; exit 1; }
[ "$(code3b)" = "909090909090" ] || { echo "FAIL: fog button display changed unexpectedly"; exit 1; }
for i in 1 2 3 4 5 6 7 8; do xdotool mousemove 800 600 click 4; sleep 0.25; done
xdotool mousemove 1088 901 click 1
sleep 0.4
[ "$(code3b)" = "0f84a2010000" ] || { echo "FAIL: toggle 4 off"; exit 1; }
xdotool mousemove 1088 729 click 1
sleep 0.4
[ "$(code3a)" = "41564155" ] || { echo "FAIL: toggle 3 off"; exit 1; }
xdotool mousemove 1088 385 click 1
sleep 0.4
C3="$(code1)"
[ "$C3" = "e92ba860fe" ] || { echo "FAIL: toggle 1 off -> $C3"; exit 1; }
xdotool mousemove 1088 557 click 1
sleep 0.4
C4="$(code)"
echo "关闭后机器码: $C3 / $C4 / $(code3a) / $(code3b) / $(code3c)"
[ "$C4" = "55534883" ] || { echo "FAIL: toggle 2 off -> $C4"; exit 1; }
import -window root "$OUT/04-off-again.png"

echo "== 未知机器码场景（第 1 行改成 deadbeef）"
printf '\336\255\276\357\000' | dd of="$PATCH_FILE" bs=1 seek=63931344 conv=notrunc 2>/dev/null
xdotool mousemove 1080 62 click 1   # 刷新状态：重新读取
sleep 1.2
import -window root "$OUT/05-unknown.png"
echo "未知机器码: $(code1)"
# 未知状态下开关应置灰禁用：点击不写文件，只弹提示
xdotool mousemove 1088 385 click 1
sleep 0.5
import -window root "$OUT/06-unknown-click.png"
C3="$(code1)"
echo "未知状态点击后机器码: $C3"
[ "$C3" = "deadbeef00" ] || { echo "FAIL: unknown toggle should be disabled, got $C3"; exit 1; }

echo "WELCOME TOGGLE OK -> $OUT"
