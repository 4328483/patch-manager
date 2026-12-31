#!/bin/sh
# home_mount.sh — 首页「挂载状态」回归测试（开发机，用临时补丁目录/目标目录 + 硬链接模拟 bind 挂载）
# 判定依据与车机一致：补丁文件与目标文件 st_dev + st_ino 相同视为已挂载。
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/preview/home-mount}"
mkdir -p "$OUT"
TMP="$(mktemp -d /tmp/pm-home.XXXXXX)"
PATCH_DIR="$TMP/patch"; TARGET_DIR="$TMP/target"; HOME_DIR="$TMP/home"
mkdir -p "$PATCH_DIR" "$TARGET_DIR" "$HOME_DIR"
trap 'rm -rf "$TMP"' EXIT

# 两个补丁文件：libA 未挂载（目标独立文件）；libB 目标不存在
printf 'patch-a\n' > "$PATCH_DIR/libA.so.1.0.0.patch"
printf 'orig-a\n' > "$TARGET_DIR/libA.so.1.0.0"
printf 'patch-b\n' > "$PATCH_DIR/libB.so.1.0.0.patch"

export PATCHMANAGER_PATCH_DIR="$PATCH_DIR" PATCHMANAGER_TARGET_DIR="$TARGET_DIR"
run_shot() {
    xvfb-run -a -s "-screen 0 1600x1200x24" "$ROOT/bin/patchmanagerd" --shot "$1" \
        --page 0 --width 1180 --height 1040 --home "$HOME_DIR" >/dev/null 2>&1
}
run_shot "$OUT/01-unmounted.png"

# 用硬链接模拟 bind 挂载（同 inode，检测结果与 mount --bind 相同）
rm -f "$TARGET_DIR/libA.so.1.0.0"
ln "$PATCH_DIR/libA.so.1.0.0.patch" "$TARGET_DIR/libA.so.1.0.0"
run_shot "$OUT/02-one-mounted.png"

[ -s "$OUT/01-unmounted.png" ] && [ -s "$OUT/02-one-mounted.png" ] || { echo "FAIL: screenshots missing"; exit 1; }
cmp -s "$OUT/01-unmounted.png" "$OUT/02-one-mounted.png" && { echo "FAIL: mounted state did not change UI"; exit 1; }

# 再建一个目标文件并挂载（硬链接），验证 2/2 全挂载
printf 'orig-b\n' > "$TARGET_DIR/libB.so.1.0.0"
rm -f "$TARGET_DIR/libB.so.1.0.0"
ln "$PATCH_DIR/libB.so.1.0.0.patch" "$TARGET_DIR/libB.so.1.0.0"
run_shot "$OUT/03-all-mounted.png"

# 模拟「被其它来源挂载」：用伪造 mountinfo 让 libA 来源指向 external 文件（不同 inode）
mkdir -p "$TMP/external"
printf 'external-lib-a\n' > "$TMP/external/libA.so.1.0.0"
rm -f "$TARGET_DIR/libA.so.1.0.0" "$TARGET_DIR/libB.so.1.0.0"
printf 'orig-a2\n' > "$TARGET_DIR/libA.so.1.0.0"
printf 'orig-b2\n' > "$TARGET_DIR/libB.so.1.0.0"
cat > "$TMP/mountinfo" <<EOF
24 1 0:999 / /var rw - ext4 /dev/fake rw
601 24 0:999 $TMP/external/libA.so.1.0.0 $TARGET_DIR/libA.so.1.0.0 rw - ext4 /dev/fake rw
EOF
export PATCHMANAGER_MOUNTINFO="$TMP/mountinfo"
run_shot "$OUT/04-other-source.png"
unset PATCHMANAGER_MOUNTINFO

cmp -s "$OUT/04-other-source.png" "$OUT/01-unmounted.png" && { echo "FAIL: other-source state did not change UI"; exit 1; }

# 回归：覆盖挂载已生效（目标 inode 与补丁相同）但 mountinfo 中本目录条目 id(563) 小于下层 car-menu 条目 id(601)
ln "$PATCH_DIR/libA.so.1.0.0.patch" "$TARGET_DIR/libA.so.1.0.0.tmp" && mv -f "$TARGET_DIR/libA.so.1.0.0.tmp" "$TARGET_DIR/libA.so.1.0.0"
cat > "$TMP/mountinfo-overlay" <<EOF
24 1 0:999 / /var rw - ext4 /dev/fake rw
601 24 0:999 /car-menu/libA.patch $TARGET_DIR/libA.so.1.0.0 rw - ext4 /dev/fake rw
563 601 0:999 /wany/patchmanager/patch/libA.so.1.0.0.patch $TARGET_DIR/libA.so.1.0.0 rw - ext4 /dev/fake rw
EOF
PATCHMANAGER_MOUNTINFO="$TMP/mountinfo-overlay" run_shot "$OUT/05-overlay-smaller-id.png"
cmp -s "$OUT/05-overlay-smaller-id.png" "$OUT/04-other-source.png" && { echo "FAIL: overlay with smaller mount id still shown as other-source"; exit 1; }
echo "HOME MOUNT OK -> $OUT"
