#!/bin/sh
# sys_toggle.sh — 「系统功能」配置变化不自动重启 + 远程摄像头访问 + 喷漆车间自定义车膜读写回归测试
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/preview/sys-toggle}"
mkdir -p "$OUT"
DISP=":${SYS_DISPLAY:-91}"
W=1180
H=1040
TMP="$(mktemp -d /tmp/pm-sys.XXXXXX)"
HOME_DIR="$TMP/home"; RUN_DIR="$TMP/run"
mkdir -p "$HOME_DIR" "$RUN_DIR"
PATCH_FILE="$TMP/libQtCarUtils.so.1.0.0.patch"
GUI_PATCH="$TMP/libQtCarGUI.so.1.0.0.patch"
VAPI_PATCH="$TMP/libQtCarVAPI.so.1.0.0.patch"
SERVER_PATCH="$TMP/QtCarServer.patch"

truncate -s 6000000 "$PATCH_FILE"
truncate -s 87850936 "$GUI_PATCH"
truncate -s 14616344 "$VAPI_PATCH"
truncate -s 22433000 "$SERVER_PATCH"

python3 - "$PATCH_FILE" "$GUI_PATCH" "$VAPI_PATCH" "$SERVER_PATCH" <<'PY'
import sys
utils, gui, vapi, server = sys.argv[1:5]
with open(utils, 'r+b') as f:
    f.seek(4704979)
    f.write(bytes.fromhex('0f84b7040000'))
pts = {
    gui: [(63903152, '55534883ec28'), (63858263, '7527'), (63903552, '415653'),
          (63903760, '55534883ec38'), (63858336, '55534883ec38'),
          (68471754, '7414'), (68472423, '7407'), (68474455, '7407')],
    vapi: [(7613104, '55534883ec28'), (7568215, '7527'), (7613504, '415653'),
           (7613712, '55534883ec38'), (7568288, '55534883ec38')],
    server: [(12733312, '55534883ec28'), (12733840, '415455534883'),
             (12734096, '5553488d3507'), (12682871, '7527'),
             (12683120, '5553488d35e7')],
}
for path, entries in pts.items():
    with open(path, 'r+b') as f:
        for off, code in entries:
            f.seek(off)
            f.write(bytes.fromhex(code))
PY

code() { od -An -tx1 -j 4704979 -N 6 "$PATCH_FILE" | tr -d ' \n'; }

check_camera() {
    python3 - "$1" "$GUI_PATCH" "$VAPI_PATCH" "$SERVER_PATCH" <<'PY'
import sys
mode = sys.argv[1]
gui, vapi, server = sys.argv[2:5]
pts = {
    gui: [(63903152, '55534883ec28', 'b001c3909090'),
          (63858263, '7527', 'eb27'),
          (63903552, '415653', 'b001c3'),
          (63903760, '55534883ec38', 'b001c3909090'),
          (63858336, '55534883ec38', 'b001c3909090')],
    vapi: [(7613104, '55534883ec28', 'b001c3909090'),
           (7568215, '7527', 'eb27'),
           (7613504, '415653', 'b001c3'),
           (7613712, '55534883ec38', 'b001c3909090'),
           (7568288, '55534883ec38', 'b001c3909090')],
    server: [(12733312, '55534883ec28', 'b001c3909090'),
             (12733840, '415455534883', 'b001c3909090'),
             (12734096, '5553488d3507', 'b001c3909090'),
             (12682871, '7527', 'eb27'),
             (12683120, '5553488d35e7', 'b001c3909090')],
}
bad = []
for path, entries in pts.items():
    for off, orig, applied in entries:
        want = bytes.fromhex(applied if mode == 'on' else orig)
        with open(path, 'rb') as f:
            f.seek(off)
            got = f.read(len(want))
        if got != want:
            bad.append(f'{path}@{off}: {got.hex()} != {want.hex()}')
if bad:
    print('\n'.join(bad))
    sys.exit(1)
PY
}

check_wrap() {
    python3 - "$1" "$GUI_PATCH" <<'PY'
import sys
mode = sys.argv[1]
gui = sys.argv[2]
pts = [(68471754, '7414', 'eb14'),
       (68472423, '7407', 'eb07'),
       (68474455, '7407', 'eb07')]
bad = []
for off, orig, applied in pts:
    want = bytes.fromhex(applied if mode == 'on' else orig)
    with open(gui, 'rb') as f:
        f.seek(off)
        got = f.read(len(want))
    if got != want:
        bad.append(f'{gui}@{off}: {got.hex()} != {want.hex()}')
if bad:
    print('\n'.join(bad))
    sys.exit(1)
PY
}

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
export PATCHMANAGER_UTILS_PATCH_FILE="$PATCH_FILE"
export PATCHMANAGER_PATCH_FILE="$GUI_PATCH"
export PATCHMANAGER_VAPI_PATCH_FILE="$VAPI_PATCH"
export PATCHMANAGER_SERVER_PATCH_FILE="$SERVER_PATCH"

"$ROOT/bin/patchmanagerd" --home "$HOME_DIR" --run-dir "$RUN_DIR" >"$TMP/daemon.log" 2>&1 &
DAEMON_PID=$!
sleep 0.5
[ -S "$RUN_DIR/shell.sock" ] || { echo "FAIL: socket not created"; cat "$TMP/daemon.log"; exit 1; }

"$ROOT/bin/patchmanager-shell" --name WebApp.tesla.patchmanager --width $W --height $H \
    --socket "$RUN_DIR/shell.sock" >"$TMP/shell.log" 2>&1 &
SHELL_PID=$!
sleep 1.2

echo "== 切到侧栏「系统功能」"
xdotool mousemove 100 584 click 1
sleep 0.5

echo "初始机器码: $(code)"
[ "$(code)" = "0f84b7040000" ] || { echo "FAIL: initial code"; exit 1; }
check_camera off || { echo "FAIL: initial camera code"; exit 1; }
check_wrap off || { echo "FAIL: initial wrap code"; exit 1; }
import -window root "$OUT/01-off.png"

echo "== 点击 01 开关打开（整行可点）"
xdotool mousemove 1088 463 click 1
sleep 0.5
C1="$(code)"
echo "打开后机器码: $C1"
[ "$C1" = "e94803000090" ] || { echo "FAIL: toggle on -> $C1"; cat "$TMP/daemon.log"; exit 1; }
import -window root "$OUT/02-on.png"

echo "== 再点一下 01 关闭"
xdotool mousemove 1088 463 click 1
sleep 0.5
C2="$(code)"
echo "关闭后机器码: $C2"
[ "$C2" = "0f84b7040000" ] || { echo "FAIL: toggle off -> $C2"; cat "$TMP/daemon.log"; exit 1; }
import -window root "$OUT/03-off-again.png"

echo "== 点击 02 远程摄像头访问打开（跨 3 个文件 15 处）"
xdotool mousemove 1088 635 click 1
sleep 0.8
check_camera on || { echo "FAIL: camera toggle on"; cat "$TMP/daemon.log"; exit 1; }
import -window root "$OUT/04-camera-on.png"

echo "== 再点一下 02 恢复原厂"
xdotool mousemove 1088 635 click 1
sleep 0.8
check_camera off || { echo "FAIL: camera toggle off"; cat "$TMP/daemon.log"; exit 1; }
import -window root "$OUT/05-camera-off-again.png"

echo "== 点击 03 喷漆车间自定义车膜打开（GUI 3 处）"
xdotool mousemove 1088 807 click 1
sleep 0.8
check_wrap on || { echo "FAIL: wrap toggle on"; cat "$TMP/daemon.log"; exit 1; }
import -window root "$OUT/06-wrap-on.png"

echo "== 再点一下 03 恢复原厂"
xdotool mousemove 1088 807 click 1
sleep 0.8
check_wrap off || { echo "FAIL: wrap toggle off"; cat "$TMP/daemon.log"; exit 1; }
import -window root "$OUT/07-wrap-off-again.png"

echo "== 未知机器码场景（把 01 改成 deadbeef00）"
python3 - "$PATCH_FILE" <<'PY'
import sys
p = sys.argv[1]
with open(p, 'r+b') as f:
    f.seek(4704979)
    f.write(bytes.fromhex('deadbeef00'))
PY
xdotool mousemove 1080 62 click 1
sleep 1.2
import -window root "$OUT/08-unknown.png"
echo "未知机器码: $(code)"
xdotool mousemove 1088 463 click 1
sleep 0.5
import -window root "$OUT/09-unknown-click.png"
C3="$(code)"
echo "未知状态点击后机器码: $C3"
[ "$C3" = "deadbeef0000" ] || { echo "FAIL: unknown toggle overwritten, got $C3"; exit 1; }

echo "SYS TOGGLE OK -> $OUT"
