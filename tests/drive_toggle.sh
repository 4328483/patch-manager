#!/bin/sh
# drive_toggle.sh — 「驾驶动态」P06/P10 2 个开关的读写回归测试（开发机 Xvfb，临时稀疏补丁文件）
# 验证：第 1 行 63938864（5B）；第 2 行合并写入 66724871（6B）+ 66725080（2B）；未知机器码置灰禁用。
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/preview/drive-toggle}"
mkdir -p "$OUT"
DISP=":${DRIVE_DISPLAY:-93}"
W=1180
H=1040
TMP="$(mktemp -d /tmp/pm-drive.XXXXXX)"
HOME_DIR="$TMP/home"; RUN_DIR="$TMP/run"
mkdir -p "$HOME_DIR" "$RUN_DIR"
PATCH_FILE="$TMP/libQtCarGUI.so.1.0.0.patch"

truncate -s 60000000 "$PATCH_FILE"
python3 - "$PATCH_FILE" <<'PY'
import sys
p = sys.argv[1]
with open(p, 'r+b') as f:
    f.seek(63938864); f.write(bytes.fromhex('4883ec08e8'))
    f.seek(66724871); f.write(bytes.fromhex('0f85a3000000'))
    f.seek(66725080); f.write(bytes.fromhex('7579'))
PY

code()  { od -An -tx1 -j 63938864 -N 5 "$PATCH_FILE" | tr -d ' \n'; }
code2() { od -An -tx1 -j 66724871 -N 6 "$PATCH_FILE" | tr -d ' \n'; }
code3() { od -An -tx1 -j 66725080 -N 2 "$PATCH_FILE" | tr -d ' \n'; }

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

echo "== 切到侧栏「驾驶动态」(100,422)"
xdotool mousemove 100 422 click 1
sleep 0.5

echo "初始机器码: $(code) / $(code2) / $(code3)"
[ "$(code)" = "4883ec08e8" ] || { echo "FAIL: initial 1"; exit 1; }
[ "$(code2)" = "0f85a3000000" ] || { echo "FAIL: initial 2"; exit 1; }
[ "$(code3)" = "7579" ] || { echo "FAIL: initial 3"; exit 1; }
import -window root "$OUT/01-off.png"

echo "== 第 1 行 P06 牵引力控制滑块"
xdotool mousemove 1088 385 click 1
sleep 0.5
echo "打开后机器码: $(code) / $(code2) / $(code3)"
[ "$(code)" = "b001c39090" ] || { echo "FAIL: item 1 on -> $(code)"; cat "$TMP/daemon.log"; exit 1; }
import -window root "$OUT/02-p06-on.png"

echo "== 第 2 行 P10 加速模式显示三档（两处一起写入）"
xdotool mousemove 1088 557 click 1
sleep 0.5
[ "$(code2)" = "e9a400000090" ] || { echo "FAIL: item 2 offset1 on -> $(code2)"; exit 1; }
[ "$(code3)" = "eb79" ] || { echo "FAIL: item 2 offset2 on -> $(code3)"; exit 1; }
import -window root "$OUT/03-all-on.png"

echo "== 再逐行关闭恢复原厂"
xdotool mousemove 1088 385 click 1; sleep 0.4
[ "$(code)" = "4883ec08e8" ] || { echo "FAIL: item 1 off"; exit 1; }
xdotool mousemove 1088 557 click 1; sleep 0.4
[ "$(code2)" = "0f85a3000000" ] || { echo "FAIL: item 2 offset1 off"; exit 1; }
[ "$(code3)" = "7579" ] || { echo "FAIL: item 2 offset2 off"; exit 1; }
import -window root "$OUT/04-off-again.png"

echo "== 未知机器码场景（第 2 行第 1 处改成 deadbeefcafe）"
python3 - "$PATCH_FILE" <<'PY'
import sys
p = sys.argv[1]
with open(p, 'r+b') as f:
    f.seek(66724871)
    f.write(bytes.fromhex('deadbeefcafe'))
PY
xdotool mousemove 1080 62 click 1
sleep 1.2
import -window root "$OUT/05-unknown.png"
echo "未知机器码: $(code2) / $(code3)"
xdotool mousemove 1088 557 click 1
sleep 0.5
import -window root "$OUT/06-unknown-click.png"
got2="$(code2)"; got3="$(code3)"
echo "未知状态点击后机器码: $got2 / $got3"
[ "$got2" = "deadbeefcafe" ] && [ "$got3" = "7579" ] || { echo "FAIL: unknown toggle overwritten, got $got2 / $got3"; exit 1; }

echo "DRIVE TOGGLE OK -> $OUT"
