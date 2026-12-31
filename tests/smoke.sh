#!/bin/sh
# smoke.sh — 在 Xvfb 里跑完整的“守护进程 + 外壳 + 模拟点击”冒烟测试（开发机用，不装到车机）
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/preview/smoke}"
mkdir -p "$OUT"
DISP=":${SMOKE_DISPLAY:-97}"
W=1180
H=1040
TMP="$(mktemp -d /tmp/pm-smoke.XXXXXX)"
HOME_DIR="$TMP/home"; RUN_DIR="$TMP/run"
mkdir -p "$HOME_DIR" "$RUN_DIR"

cleanup() {
    [ -n "${SHELL_PID:-}" ] && kill "$SHELL_PID" 2>/dev/null || true
    [ -n "${DAEMON_PID:-}" ] && kill "$DAEMON_PID" 2>/dev/null || true
    [ -n "${XVFB_PID:-}" ] && kill "$XVFB_PID" 2>/dev/null || true
    rm -rf "$TMP"
}
trap cleanup EXIT

Xvfb "$DISP" -screen 0 1180x1040x24 >/dev/null 2>&1 &
XVFB_PID=$!
sleep 0.8
export DISPLAY="$DISP"
export FAKE_PID_DIR="$TMP"
cat > "$TMP/fake_status.sh" <<'EOF'
#!/bin/sh
svc="$1"
case "$svc" in
  qtcar-vehicle) f="$FAKE_PID_DIR/vehicle.pid" ;;
  qtcar-carserver) f="$FAKE_PID_DIR/carserver.pid" ;;
  *) f="$FAKE_PID_DIR/other.pid" ;;
esac
pid=$(cat "$f" 2>/dev/null || echo 100)
echo "run: /service/$svc: (pid $pid) 1s; run: log: (pid 1) 1s"
EOF
chmod +x "$TMP/fake_status.sh"
echo 111 > "$TMP/vehicle.pid"
echo 222 > "$TMP/carserver.pid"
export PATCHMANAGER_SV_STATUS_CMD="$TMP/fake_status.sh"
export PATCHMANAGER_RESTART_CMD=true   # 冒烟测试里不真的重启 QtCar
export PATCHMANAGER_RESTART_VEHICLE_CMD="echo 211 > '$TMP/vehicle.pid'"
export PATCHMANAGER_RESTART_CARSERVER_CMD="echo 322 > '$TMP/carserver.pid'"
export PATCHMANAGER_RESTART_CHEYU_CMD="echo cheyu > '$TMP/cheyu.restarted'"
export PATCHMANAGER_ENTER_SERVICE_MODE_CMD="echo maintenance > '$TMP/maintenance.entered'"

"$ROOT/bin/patchmanagerd" --home "$HOME_DIR" --run-dir "$RUN_DIR" >"$TMP/daemon.log" 2>&1 &
DAEMON_PID=$!
sleep 0.5
[ -S "$RUN_DIR/shell.sock" ] || { echo "FAIL: socket not created"; cat "$TMP/daemon.log"; exit 1; }

"$ROOT/bin/patchmanager-shell" --name WebApp.tesla.patchmanager --width $W --height $H \
    --socket "$RUN_DIR/shell.sock" >"$TMP/shell.log" 2>&1 &
SHELL_PID=$!
sleep 1.2

echo "== 窗口（应出现 WebApp.tesla.patchmanager, ${W}x${H}）"
xwininfo -root -tree | grep -i "patchmanager" || { echo "FAIL: window not found"; cat "$TMP/shell.log"; exit 1; }

import -window root "$OUT/01-home.png"

echo "== 点击侧栏「个性功能」(100,206)"
xdotool mousemove 100 206 click 1
sleep 0.5
import -window root "$OUT/02-welcome.png"

echo "== 点击侧栏「行车播放」(100,260)"
xdotool mousemove 100 260 click 1
sleep 0.5
import -window root "$OUT/04-theater.png"

echo "== 点击「刷新状态」(1080,62)"
xdotool mousemove 1080 62 click 1
sleep 0.15
import -window root "$OUT/05-refresh-spin.png"
sleep 1.0
import -window root "$OUT/06-refresh-toast.png"
sleep 2.2

echo "== 点击「重启 QtCar」按钮（测试用 PATCHMANAGER_RESTART_CMD=true，不真正重启）"
xdotool mousemove 950 62 click 1
sleep 0.5
import -window root "$OUT/06b-restart-toast.png"
sleep 1.2

echo "== 点击侧栏「重启 qtcar-vehicle」(140,737)"
xdotool mousemove 140 737 click 1
sleep 0.5
import -window root "$OUT/06c-restart-vehicle-toast.png"
sleep 1.2

echo "== 点击侧栏「重启 qtcar-carserver」(140,793)"
xdotool mousemove 140 793 click 1
sleep 0.5
import -window root "$OUT/06d-restart-carserver-toast.png"
sleep 1.2

echo "== 点击侧栏「重启车鱼视听服务」(140,849)"
xdotool mousemove 140 849 click 1
sleep 0.5
[ -f "$TMP/cheyu.restarted" ] || { echo "FAIL: restart cheyu command not triggered"; cat "$TMP/daemon.log"; exit 1; }
import -window root "$OUT/06e-restart-cheyu-toast.png"
sleep 1.2

echo "== 点击侧栏「进入维护模式」(140,905)"
xdotool mousemove 140 905 click 1
sleep 0.5
[ -f "$TMP/maintenance.entered" ] || { echo "FAIL: enter maintenance mode command not triggered"; cat "$TMP/daemon.log"; exit 1; }
import -window root "$OUT/06f-enter-maintenance-toast.png"
sleep 1.2

echo "== 收起侧栏 (34,93)"
xdotool mousemove 34 93 click 1
sleep 0.5
import -window root "$OUT/07-collapsed.png"
echo "prefs: $(cat "$HOME_DIR/sidebar.collapsed" 2>/dev/null || echo missing)"
xdotool mousemove 38 93 click 1
sleep 0.4
import -window root "$OUT/08-expanded.png"

echo "== 键盘 → 切换页面，再点击「辅助驾驶」(100,314) 与「FSD控制权」(100,368)"
xdotool key Right; sleep 0.4
xdotool mousemove 100 314 click 1; sleep 0.4
import -window root "$OUT/09-fsd.png"
xdotool mousemove 100 368 click 1; sleep 0.4
import -window root "$OUT/09b-fsdctrl.png"

echo "== 通知与重连（PAUSE / WAKE / 杀 daemon 后重连）"
"$ROOT/bin/patchmanager-shell" --socket "$RUN_DIR/shell.sock" --notify pause
"$ROOT/bin/patchmanager-shell" --socket "$RUN_DIR/shell.sock" --notify wake
kill "$DAEMON_PID"; wait "$DAEMON_PID" 2>/dev/null || true
sleep 0.6
win_gone=$(xwininfo -root -tree | grep -ci "patchmanager" || true)
echo "daemon 停止后窗口数: $win_gone"
"$ROOT/bin/patchmanagerd" --home "$HOME_DIR" --run-dir "$RUN_DIR" >>"$TMP/daemon.log" 2>&1 &
DAEMON_PID=$!
sleep 1.6
win_back=$(xwininfo -root -tree | grep -ci "patchmanager" || true)
echo "daemon 重启后窗口数: $win_back"
import -window root "$OUT/10-reconnected.png"

echo "== 关闭后再打开（同一 daemon，EGL 上下文重建，验证字形纹理重建）"
kill "$SHELL_PID"; wait "$SHELL_PID" 2>/dev/null || true
sleep 0.5
"$ROOT/bin/patchmanager-shell" --name WebApp.tesla.patchmanager --width $W --height $H \
    --socket "$RUN_DIR/shell.sock" >"$TMP/shell2.log" 2>&1 &
SHELL_PID=$!
sleep 1.2
import -window root "$OUT/11-reopen.png"
grep -q "window destroyed" "$TMP/daemon.log" || { echo "FAIL: window not destroyed on close"; exit 1; }
xwininfo -root -tree | grep -qi "WebApp.tesla.patchmanager" || { echo "FAIL: window not reopened"; exit 1; }

echo "== daemon 日志"
cat "$TMP/daemon.log"
echo "== shell 日志"
cat "$TMP/shell.log"
[ "$win_gone" = "0" ] && [ "$win_back" = "1" ] || { echo "FAIL: reconnect"; exit 1; }
echo "SMOKE OK -> $OUT"