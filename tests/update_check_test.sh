#!/bin/sh
# update_check_test.sh — scripts/update.sh 的更新清单解析 / 版本比较回归测试
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TMP="$(mktemp -d /tmp/pm-update-test.XXXXXX)"
trap 'rm -rf "$TMP"' EXIT
HOME_DIR="$TMP/home"
WORK="$HOME_DIR/update"
mkdir -p "$HOME_DIR"
MANIFEST_URL="file://$TMP/manifest.json"
SHA="0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"

write_manifest() {
    ver="$1"
    cat >"$TMP/manifest.json" <<EOF
{
  "version": "$ver",
  "url": "file://$TMP/patch-manager-$ver.tar.gz",
  "sha256": "$SHA",
  "size": 1234,
  "firmware": ["2026.26.300.12"],
  "notes": "测试更新说明"
}
EOF
}

run_update() {
    PATCHMANAGER_HOME="$HOME_DIR" \
    PATCHMANAGER_CURRENT_VERSION="0.1.63" \
    PATCHMANAGER_UPDATE_MANIFEST_URL="$MANIFEST_URL" \
    sh "$ROOT/scripts/update.sh" "$1" >/dev/null 2>&1 || true
}

write_manifest 0.1.64
run_update check
grep -qx 'phase=available' "$WORK/status.txt" || { echo "FAIL: available phase"; cat "$WORK/status.txt"; exit 1; }
grep -qx 'latest=0.1.64' "$WORK/status.txt" || { echo "FAIL: latest version"; exit 1; }
grep -qx 'notes=测试更新说明' "$WORK/status.txt" || { echo "FAIL: notes"; exit 1; }

write_manifest 0.1.63
run_update check
grep -qx 'phase=uptodate' "$WORK/status.txt" || { echo "FAIL: uptodate phase"; cat "$WORK/status.txt"; exit 1; }

write_manifest 0.1.62
run_update check
grep -qx 'phase=uptodate' "$WORK/status.txt" || { echo "FAIL: older remote should be uptodate"; exit 1; }

echo "{" >"$TMP/manifest.json"
run_update check
grep -qx 'phase=error' "$WORK/status.txt" || { echo "FAIL: bad manifest should error"; cat "$WORK/status.txt"; exit 1; }

write_manifest 0.1.64
run_update apply
grep -qx 'phase=error' "$WORK/status.txt" || { echo "FAIL: non-HTTPS update URL must be rejected"; cat "$WORK/status.txt"; exit 1; }

echo "UPDATE SCRIPT CHECK OK"
