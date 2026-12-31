#!/bin/sh
# ap_toggle.sh — 「辅助驾驶」4 个开关的读写回归测试（开发机 Xvfb，临时稀疏补丁文件）
# 验证：智能召唤四处距离补丁同时写入/恢复；自动泊车界面限制解除门控写入/恢复；
#       自动换挡 GUI/VAPI 各 2 处写入/恢复；AP 速度限制 VAPI 2 处写入/恢复；未知机器码置灰禁用。
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/preview/fsd-toggle}"
mkdir -p "$OUT"
DISP=":${FSD_DISPLAY:-92}"
W=1180
H=1040
TMP="$(mktemp -d /tmp/pm-fsd.XXXXXX)"
HOME_DIR="$TMP/home"; RUN_DIR="$TMP/run"
mkdir -p "$HOME_DIR" "$RUN_DIR"
PATCH_FILE="$TMP/libQtCarGUI.so.1.0.0.patch"
VAPI_FILE="$TMP/libQtCarVAPI.so.1.0.0.patch"

truncate -s 90000000 "$PATCH_FILE"
truncate -s 9000000 "$VAPI_FILE"
python3 - "$PATCH_FILE" "$VAPI_FILE" <<'PY'
import sys
p, v = sys.argv[1], sys.argv[2]
with open(p, 'r+b') as f:
    f.seek(47448929)
    f.write(bytes.fromhex('c5f857c06685c90f85b2010000c5fa114318'))
    f.seek(47448961)
    f.write(bytes.fromhex('c5f857c06685c90f8582010000c5fa11431c'))
    f.seek(47434161)
    f.write(bytes.fromhex('c5f157c94889dfc5f25a45184c89eec5fb11442428'))
    f.seek(47434213)
    f.write(bytes.fromhex('c5e957d24889dfc5ea5a451c4c89eec5fb11442428'))
    f.seek(37831460)
    f.write(bytes.fromhex('74a1'))
    f.seek(37831786)
    f.write(bytes.fromhex('7524'))
    f.seek(37835904)
    f.write(bytes.fromhex('746e'))
    f.seek(37910090)
    f.write(bytes.fromhex('0f85b0020000'))
    f.seek(37840039)
    f.write(bytes.fromhex('7737'))
    # 03 自动换挡（GUI 2 处）
    f.seek(63850464)
    f.write(bytes.fromhex('4883ec08'))
    f.seek(63850512)
    f.write(bytes.fromhex('55534883'))
with open(v, 'r+b') as f:
    # 03 自动换挡（VAPI 2 处）
    f.seek(7560416)
    f.write(bytes.fromhex('4883ec08'))
    f.seek(7560464)
    f.write(bytes.fromhex('55534883'))
    # 04 AP 速度限制（VAPI 2 处）
    f.seek(7897235)
    f.write(bytes.fromhex('83e07f'))
    f.seek(7901953)
    f.write(bytes.fromhex('83e001'))
PY

code1a() { od -An -tx1 -j 47448929 -N 18 "$PATCH_FILE" | tr -d ' \n'; }
code1b() { od -An -tx1 -j 47448961 -N 18 "$PATCH_FILE" | tr -d ' \n'; }
code1c() { od -An -tx1 -j 47434161 -N 21 "$PATCH_FILE" | tr -d ' \n'; }
code1d() { od -An -tx1 -j 47434213 -N 21 "$PATCH_FILE" | tr -d ' \n'; }
code2a() { od -An -tx1 -j 37831460 -N 2 "$PATCH_FILE" | tr -d ' \n'; }
code2b() { od -An -tx1 -j 37831786 -N 2 "$PATCH_FILE" | tr -d ' \n'; }
code2c() { od -An -tx1 -j 37835904 -N 2 "$PATCH_FILE" | tr -d ' \n'; }
code2d() { od -An -tx1 -j 37910090 -N 6 "$PATCH_FILE" | tr -d ' \n'; }
code2e() { od -An -tx1 -j 37840039 -N 2 "$PATCH_FILE" | tr -d ' \n'; }
code3g1() { od -An -tx1 -j 63850464 -N 4 "$PATCH_FILE" | tr -d ' \n'; }
code3g2() { od -An -tx1 -j 63850512 -N 4 "$PATCH_FILE" | tr -d ' \n'; }
code3v1() { od -An -tx1 -j 7560416 -N 4 "$VAPI_FILE" | tr -d ' \n'; }
code3v2() { od -An -tx1 -j 7560464 -N 4 "$VAPI_FILE" | tr -d ' \n'; }
code4a() { od -An -tx1 -j 7897235 -N 3 "$VAPI_FILE" | tr -d ' \n'; }
code4b() { od -An -tx1 -j 7901953 -N 3 "$VAPI_FILE" | tr -d ' \n'; }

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
export PATCHMANAGER_VAPI_PATCH_FILE="$VAPI_FILE"

"$ROOT/bin/patchmanagerd" --home "$HOME_DIR" --run-dir "$RUN_DIR" >"$TMP/daemon.log" 2>&1 &
DAEMON_PID=$!
sleep 0.5
[ -S "$RUN_DIR/shell.sock" ] || { echo "FAIL: socket not created"; cat "$TMP/daemon.log"; exit 1; }

"$ROOT/bin/patchmanager-shell" --name WebApp.tesla.patchmanager --width $W --height $H \
    --socket "$RUN_DIR/shell.sock" >"$TMP/shell.log" 2>&1 &
SHELL_PID=$!
sleep 1.2

echo "== 切到侧栏「辅助驾驶」(100,314)"
xdotool mousemove 100 314 click 1
sleep 0.5

ORIG1A="c5f857c06685c90f85b2010000c5fa114318"
ORIG1B="c5f857c06685c90f8582010000c5fa11431c"
ON1A="c7431800007a449090909090909090909090"
ON1B="c7431c00007a449090909090909090909090"
ORIG1C="c5f157c94889dfc5f25a45184c89eec5fb11442428"
ORIG1D="c5e957d24889dfc5ea5a451c4c89eec5fb11442428"
ON1C="48b80000000000408f4048894424284889df4c89ee"
ON1D="48b80000000000408f4048894424284889df4c89ee"
UNKNOWN1A="deadbeef0085c90f85b2010000c5fa114318"
ORIG2A="74a1"; ORIG2B="7524"; ORIG2C="746e"; ORIG2D="0f85b0020000"; ORIG2E="7737"
ON2A="9090"; ON2B="eb24"; ON2C="9090"; ON2D="e9b102000090"; ON2E="9090"

echo "初始机器码: $(code1a) | $(code1b) | $(code1c) | $(code1d) | $(code2a) | $(code2b) | $(code2c) | $(code2d) | $(code2e)"
[ "$(code1a)" = "$ORIG1A" ] || { echo "FAIL: initial item1a"; exit 1; }
[ "$(code1b)" = "$ORIG1B" ] || { echo "FAIL: initial item1b"; exit 1; }
[ "$(code1c)" = "$ORIG1C" ] || { echo "FAIL: initial item1c"; exit 1; }
[ "$(code1d)" = "$ORIG1D" ] || { echo "FAIL: initial item1d"; exit 1; }
[ "$(code2a)" = "$ORIG2A" ] || { echo "FAIL: initial item2a"; exit 1; }
[ "$(code2b)" = "$ORIG2B" ] || { echo "FAIL: initial item2b"; exit 1; }
[ "$(code2c)" = "$ORIG2C" ] || { echo "FAIL: initial item2c"; exit 1; }
[ "$(code2d)" = "$ORIG2D" ] || { echo "FAIL: initial item2d"; exit 1; }
[ "$(code2e)" = "$ORIG2E" ] || { echo "FAIL: initial item2e"; exit 1; }
import -window root "$OUT/01-off.png"

echo "== 点击第 1 行开关打开（智能召唤距离，四处同时写）"
xdotool mousemove 1088 411 click 1
sleep 0.5
[ "$(code1a)" = "$ON1A" ] || { echo "FAIL: item1a on -> $(code1a)"; exit 1; }
[ "$(code1b)" = "$ON1B" ] || { echo "FAIL: item1b on -> $(code1b)"; exit 1; }
[ "$(code1c)" = "$ON1C" ] || { echo "FAIL: item1c on -> $(code1c)"; exit 1; }
[ "$(code1d)" = "$ON1D" ] || { echo "FAIL: item1d on -> $(code1d)"; exit 1; }

echo "== 点击第 2 行开关打开（解除自动泊车界面限制，五处同时写）"
xdotool mousemove 1088 583 click 1
sleep 0.5
[ "$(code2a)" = "$ON2A" ] || { echo "FAIL: item2a on -> $(code2a)"; exit 1; }
[ "$(code2b)" = "$ON2B" ] || { echo "FAIL: item2b on -> $(code2b)"; exit 1; }
[ "$(code2c)" = "$ON2C" ] || { echo "FAIL: item2c on -> $(code2c)"; exit 1; }
[ "$(code2d)" = "$ON2D" ] || { echo "FAIL: item2d on -> $(code2d)"; exit 1; }
[ "$(code2e)" = "$ON2E" ] || { echo "FAIL: item2e on -> $(code2e)"; exit 1; }
import -window root "$OUT/02-on.png"

echo "== 再点一下第 2 行关闭"
xdotool mousemove 1088 583 click 1
sleep 0.5
[ "$(code2a)" = "$ORIG2A" ] || { echo "FAIL: item2a off -> $(code2a)"; exit 1; }
[ "$(code2b)" = "$ORIG2B" ] || { echo "FAIL: item2b off -> $(code2b)"; exit 1; }
[ "$(code2c)" = "$ORIG2C" ] || { echo "FAIL: item2c off -> $(code2c)"; exit 1; }
[ "$(code2d)" = "$ORIG2D" ] || { echo "FAIL: item2d off -> $(code2d)"; exit 1; }
[ "$(code2e)" = "$ORIG2E" ] || { echo "FAIL: item2e off -> $(code2e)"; exit 1; }

echo "== 再点一下第 1 行关闭"
xdotool mousemove 1088 411 click 1
sleep 0.5
[ "$(code1a)" = "$ORIG1A" ] || { echo "FAIL: item1a off -> $(code1a)"; exit 1; }
[ "$(code1b)" = "$ORIG1B" ] || { echo "FAIL: item1b off -> $(code1b)"; exit 1; }
[ "$(code1c)" = "$ORIG1C" ] || { echo "FAIL: item1c off -> $(code1c)"; exit 1; }
[ "$(code1d)" = "$ORIG1D" ] || { echo "FAIL: item1d off -> $(code1d)"; exit 1; }

echo "== 点击第 3 行开关打开（自动换挡，GUI 2 处 + VAPI 2 处同时写）"
xdotool mousemove 1088 755 click 1
sleep 0.5
[ "$(code3g1)" = "b001c390" ] || { echo "FAIL: item3 GUI 1 on -> $(code3g1)"; exit 1; }
[ "$(code3g2)" = "b001c390" ] || { echo "FAIL: item3 GUI 2 on -> $(code3g2)"; exit 1; }
[ "$(code3v1)" = "b001c390" ] || { echo "FAIL: item3 VAPI 1 on -> $(code3v1)"; exit 1; }
[ "$(code3v2)" = "b001c390" ] || { echo "FAIL: item3 VAPI 2 on -> $(code3v2)"; exit 1; }
xdotool mousemove 1088 755 click 1
sleep 0.5
[ "$(code3g1)" = "4883ec08" ] || { echo "FAIL: item3 GUI 1 off"; exit 1; }
[ "$(code3g2)" = "55534883" ] || { echo "FAIL: item3 GUI 2 off"; exit 1; }
[ "$(code3v1)" = "4883ec08" ] || { echo "FAIL: item3 VAPI 1 off"; exit 1; }
[ "$(code3v2)" = "55534883" ] || { echo "FAIL: item3 VAPI 2 off"; exit 1; }

echo "== 点击第 4 行开关打开（AP 速度限制，VAPI 2 处）"
xdotool mousemove 1088 927 click 1
sleep 0.5
[ "$(code4a)" = "83c880" ] || { echo "FAIL: item4a on -> $(code4a)"; exit 1; }
[ "$(code4b)" = "31c090" ] || { echo "FAIL: item4b on -> $(code4b)"; exit 1; }
xdotool mousemove 1088 927 click 1
sleep 0.5
[ "$(code4a)" = "83e07f" ] || { echo "FAIL: item4a off"; exit 1; }
[ "$(code4b)" = "83e001" ] || { echo "FAIL: item4b off"; exit 1; }

echo "== 未知机器码场景（第 1 行其中一处 unknown，第 2 行其中一处 unknown）"
python3 - "$PATCH_FILE" <<'PY'
import sys
p = sys.argv[1]
with open(p, 'r+b') as f:
    f.seek(47448929)
    f.write(bytes.fromhex('deadbeef00'))
    f.seek(37831460)
    f.write(bytes.fromhex('deadbeef00'))
PY
xdotool mousemove 1080 62 click 1
sleep 1.2
import -window root "$OUT/04-unknown.png"
xdotool mousemove 1088 411 click 1
sleep 0.5
[ "$(code1a)" = "$UNKNOWN1A" ] || { echo "FAIL: unknown item1 overwritten"; exit 1; }
xdotool mousemove 1088 583 click 1
sleep 0.5
[ "$(code2a)" = "dead" ] || { echo "FAIL: unknown item2 overwritten -> $(code2a)"; exit 1; }
import -window root "$OUT/05-unknown-click.png"

echo "FSD TOGGLE OK -> $OUT"
