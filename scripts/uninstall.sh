#!/bin/sh
# uninstall.sh — 彻底卸载 Patch管理器（由「关于」页卸载按钮在后台调用，运行在车机上，需要 root）
# 流程：停止守护进程 -> 移除启动器图标 -> 停止 QtCar -> 解除所有补丁挂载 -> 删除安装/运行目录 -> 重启 QtCar。
set -u
PATH="$PATH:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"
export PATH LC_ALL=C

DEST="${PATCHMANAGER_HOME:-/var/wany/patchmanager}"
RUN=/run/wany/patchmanager
ICON=/usr/tesla/UI/assets/web-apps/tesla.patchmanager
LOG=/tmp/patchmanager-uninstall.log

log() { printf '%s\n' "$*" >>"$LOG" 2>/dev/null || true; }
die() { log "ERROR: $*"; exit 1; }

[ "$(id -u)" = 0 ] || die "must run as root on the car"
[ "$DEST" = /var/wany/patchmanager ] || die "refusing to uninstall non-standard dir: $DEST"
[ -d /usr/tesla/UI ] || die "this is not a Tesla MCU (AMD) car"

: >"$LOG" 2>/dev/null || true
log "uninstall start"

# 留出一点时间让界面显示「正在卸载…」提示
sleep 1

# 1. 停止 patchmanagerd 与 keep.sh 守护循环
if [ -f "$DEST/scripts/stop.sh" ]; then
    sh "$DEST/scripts/stop.sh" >>"$LOG" 2>&1 || true
else
    p="$(cat "$RUN/pid" 2>/dev/null || true)"
    [ -n "${p:-}" ] && kill -TERM "$p" 2>/dev/null || true
fi

# 2. 移除启动器图标（web-apps 为 tmpfs bind 挂载，直接删目录即可）
rm -rf "$ICON" >>"$LOG" 2>&1 || true
rm -rf /run/wany/web-apps >>"$LOG" 2>&1 || true

# 3. 停止 QtCar 以释放 libQtCarGUI 挂载；其它常驻服务占用的库在下一步用 lazy unmount 解除
if command -v sv >/dev/null 2>&1; then
    sv stop /service/qtcar >>"$LOG" 2>&1 || true
    sleep 2
fi

# 4. 解除所有来自 patchmanager/patch 的 bind 挂载（恢复原厂文件）
MOUNTS="$(awk '$4 ~ /^\/(var\/)?wany\/patchmanager\/patch\// {print $5}' /proc/self/mountinfo 2>/dev/null | sort -r)"
if [ -n "${MOUNTS:-}" ]; then
    for m in $MOUNTS; do
        if umount "$m" >>"$LOG" 2>&1; then
            log "unmounted $m"
        elif umount -l "$m" >>"$LOG" 2>&1; then
            log "lazy-unmounted $m"
        else
            log "WARN: failed to unmount $m"
        fi
    done
fi

# 5. 删除安装目录、运行目录与更新缓存
rm -rf "$RUN" >>"$LOG" 2>&1 || true
rm -rf "$DEST" >>"$LOG" 2>&1 || true
if [ -d "$DEST" ]; then
    sleep 1
    rm -rf "$DEST" >>"$LOG" 2>&1 || true
fi

# 6. 重启 QtCar，让启动器菜单和界面重新加载
if command -v sv >/dev/null 2>&1; then
    sv start /service/qtcar >>"$LOG" 2>&1 || true
    sleep 10
fi

if [ -d "$DEST" ]; then
    log "ERROR: uninstall incomplete, directory still exists: $DEST"
    exit 1
fi
log "uninstall done"
