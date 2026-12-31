#!/bin/sh
# home_copy.sh — 首页缺少挂载文件时「一键复制到patch目录」回归测试
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/preview/home-copy}"
mkdir -p "$OUT"
TMP="$(mktemp -d /tmp/pm-copy.XXXXXX)"
PATCH_DIR="$TMP/patch"; TARGET_DIR="$TMP/target"; HOME_DIR="$TMP/home"; RUN_DIR="$TMP/run"
mkdir -p "$PATCH_DIR" "$TARGET_DIR" "$HOME_DIR" "$RUN_DIR"
DISP=":${HOME_COPY_DISPLAY:-93}"
W=1180
H=1040
FILES="libQtCarGUI.so.1.0.0 libQtCarVAPI.so.1.0.0 libQtCarUtils.so.1.0.0 ChromiumWebAppAdapter"
for f in $FILES; do printf 'orig-%s\n' "$f" > "$TARGET_DIR/$f"; done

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
export PATCHMANAGER_PATCH_DIR="$PATCH_DIR" PATCHMANAGER_TARGET_DIR="$TARGET_DIR"
"$ROOT/bin/patchmanagerd" --home "$HOME_DIR" --run-dir "$RUN_DIR" >"$TMP/daemon.log" 2>&1 &
DAEMON_PID=$!
sleep 0.5
[ -S "$RUN_DIR/shell.sock" ] || { echo "FAIL: socket not created"; cat "$TMP/daemon.log"; exit 1; }
"$ROOT/bin/patchmanager-shell" --name WebApp.tesla.patchmanager --width $W --height $H \
    --socket "$RUN_DIR/shell.sock" >"$TMP/shell.log" 2>&1 &
SHELL_PID=$!
sleep 1.2
import -window root "$OUT/01-missing.png"

echo "== 点击「一键复制到patch目录」"
xdotool mousemove 990 345 click 1
sleep 0.8
import -window root "$OUT/02-copied.png"

for f in $FILES; do
    [ -f "$PATCH_DIR/$f.patch" ] || { echo "FAIL: missing copied file $f.patch"; cat "$TMP/daemon.log"; exit 1; }
    cmp -s "$TARGET_DIR/$f" "$PATCH_DIR/$f.patch" || { echo "FAIL: content mismatch $f"; exit 1; }
done
grep -q "copy .*ok" "$TMP/daemon.log" || { echo "FAIL: no copy log"; cat "$TMP/daemon.log"; exit 1; }
echo "HOME COPY OK -> $OUT"