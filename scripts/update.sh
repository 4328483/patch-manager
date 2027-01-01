#!/bin/sh
# update.sh — patch管理器 在线更新脚本（由「关于」页在线更新按钮后台调用）
# 用法：sh update.sh check | sh update.sh apply
# 环境变量：
#   PATCHMANAGER_HOME                安装目录，默认 /var/wany/patchmanager
#   PATCHMANAGER_CURRENT_VERSION     当前版本号，默认 0.0.0
#   PATCHMANAGER_UPDATE_MANIFEST_URL 更新清单地址（默认自动尝试国内可访问的 jsDelivr / GitHub 镜像）
set -eu
PATH="$PATH:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"
export PATH LC_ALL=C

HOME_DIR="${PATCHMANAGER_HOME:-/var/wany/patchmanager}"
WORK="$HOME_DIR/update"
STATUS="$WORK/status.txt"
MANIFEST="$WORK/latest.json"
CURRENT="${PATCHMANAGER_CURRENT_VERSION:-}"
if [ -z "$CURRENT" ]; then
    for bin in "$HOME_DIR/bin/patchmanagerd" "/run/wany/patchmanager/patchmanagerd"; do
        if [ -x "$bin" ]; then
            v="$("$bin" --version 2>/dev/null | awk 'NR==1 {print $2}')"
            case "$v" in
                [0-9]*.[0-9]*.[0-9]*) CURRENT="$v"; break ;;
            esac
        fi
    done
fi
CURRENT="${CURRENT:-0.0.0}"
MANIFEST_URL="${PATCHMANAGER_UPDATE_MANIFEST_URL:-}"
LATEST=""
NOTES=""

mkdir -p "$WORK"

write_status() {
    phase="$1"
    message="$2"
    tmp="$STATUS.tmp"
    {
        printf 'phase=%s\n' "$phase"
        printf 'current=%s\n' "$CURRENT"
        printf 'latest=%s\n' "$LATEST"
        printf 'notes=%s\n' "$NOTES"
        printf 'message=%s\n' "$message"
    } >"$tmp"
    mv -f "$tmp" "$STATUS"
}

fail() {
    write_status error "$1"
    echo "update error: $1" >&2
    exit 1
}

fetch_one() {
    url="$1"
    out="$2"
    case "$url" in
        https://*|http://*|file://*) ;;
        *) echo "invalid url: $url" >&2; return 1 ;;
    esac
    rm -f "$out"
    if command -v curl >/dev/null 2>&1; then
        curl -fsSL --connect-timeout 10 --max-time 300 -o "$out" "$url" >/dev/null 2>&1
    elif command -v wget >/dev/null 2>&1; then
        wget -q -T 30 -O "$out" "$url" >/dev/null 2>&1
    else
        echo "neither curl nor wget is available" >&2
        return 1
    fi
    [ -s "$out" ]
}

# GitHub 直连在部分地区会失败：先直连，失败后依次尝试可用的镜像前缀。
fetch_file() {
    url="$1"
    out="$2"
    case "$url" in
        https://github.com/*|https://raw.githubusercontent.com/*)
            fetch_one "$url" "$out" && return 0
            fetch_one "https://gh-proxy.com/$url" "$out" && return 0
            fetch_one "https://ghproxy.net/$url" "$out" && return 0
            return 1
            ;;
        *)
            fetch_one "$url" "$out"
            ;;
    esac
}

# 更新清单默认优先从实时 GitHub 镜像获取，失败后再回退 jsDelivr CDN 和 GitHub 直连。
# （jsDelivr 的 @main 缓存可能长时间滞后，不能放在首位，否则会漏掉新版本。）
fetch_manifest() {
    if [ -n "$MANIFEST_URL" ]; then
        fetch_file "$MANIFEST_URL" "$MANIFEST"
        return $?
    fi
    for u in \
        "https://gh-proxy.com/https://raw.githubusercontent.com/4328483/patch-manager/main/latest.json" \
        "https://ghproxy.net/https://raw.githubusercontent.com/4328483/patch-manager/main/latest.json" \
        "https://fastly.jsdelivr.net/gh/4328483/patch-manager@main/latest.json" \
        "https://gcore.jsdelivr.net/gh/4328483/patch-manager@main/latest.json" \
        "https://raw.githubusercontent.com/4328483/patch-manager/main/latest.json"; do
        if fetch_one "$u" "$MANIFEST"; then return 0; fi
    done
    return 1
}

json_str() {
    key="$1"
    file="$2"
    sed -n 's/.*"'"$key"'"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$file" | head -n 1
}

json_num() {
    key="$1"
    file="$2"
    sed -n 's/.*"'"$key"'"[[:space:]]*:[[:space:]]*\([0-9][0-9]*\).*/\1/p' "$file" | head -n 1
}

version_gt() {
    awk -v a="$1" -v b="$2" 'BEGIN {
        na = split(a, x, "."); nb = split(b, y, ".");
        for (i = 1; i <= 3; i++) {
            ai = (i <= na ? x[i] + 0 : 0);
            bi = (i <= nb ? y[i] + 0 : 0);
            if (ai > bi) exit 0;
            if (ai < bi) exit 1;
        }
        exit 1;
    }'
}

read_manifest() {
    [ -s "$MANIFEST" ] || return 1
    LATEST="$(json_str version "$MANIFEST")"
    URL="$(json_str url "$MANIFEST")"
    SHA="$(json_str sha256 "$MANIFEST")"
    SIZE="$(json_num size "$MANIFEST")"
    NOTES="$(json_str notes "$MANIFEST")"
    case "$LATEST" in
        ''|*[!0-9.]*) return 1 ;;
    esac
    [ -n "$URL" ] && [ -n "$SHA" ] && [ -n "$SIZE" ]
}

do_check() {
    write_status checking "正在检查更新…"
    if ! fetch_manifest; then
        fail "检查更新失败：无法下载更新清单"
    fi
    if ! read_manifest; then
        fail "检查更新失败：更新清单格式错误"
    fi
    if version_gt "$LATEST" "$CURRENT"; then
        write_status available "发现新版本 v$LATEST"
    else
        write_status uptodate "已是最新版本 v$CURRENT"
    fi
    echo "check ok: current=$CURRENT latest=$LATEST"
}

restore_backup() {
    bk="$1"
    [ -d "$bk/bin" ] && { rm -rf "$HOME_DIR/bin"; cp -a "$bk/bin" "$HOME_DIR/"; }
    [ -d "$bk/scripts" ] && { rm -rf "$HOME_DIR/scripts"; cp -a "$bk/scripts" "$HOME_DIR/"; }
    [ -d "$bk/webapp" ] && { rm -rf "$HOME_DIR/webapp"; cp -a "$bk/webapp" "$HOME_DIR/"; }
    [ -f "$bk/SHA256SUMS" ] && cp -a "$bk/SHA256SUMS" "$HOME_DIR/SHA256SUMS"
}

do_apply() {
    write_status downloading "正在准备下载更新包…"
    rm -f "$MANIFEST"
    if ! fetch_manifest; then
        fail "下载更新清单失败"
    fi
    read_manifest || fail "更新清单格式错误"
    if ! version_gt "$LATEST" "$CURRENT"; then
        write_status uptodate "已是最新版本 v$CURRENT"
        return 0
    fi
    case "$URL" in
        https://*) ;;
        *) fail "更新包地址不是 HTTPS，已拒绝安装" ;;
    esac

    write_status downloading "正在下载 v$LATEST…"
    PKG="$WORK/patch-manager-$LATEST.tar.gz"
    fetch_file "$URL" "$PKG" || fail "下载更新包失败"
    GOT_SIZE="$(wc -c < "$PKG" | tr -d ' ')"
    [ "$GOT_SIZE" = "$SIZE" ] || fail "安装包大小校验失败"
    GOT_SHA="$(sha256sum "$PKG" | awk '{print $1}')"
    [ "$GOT_SHA" = "$SHA" ] || fail "安装包 SHA256 校验失败"

    write_status installing "校验通过，正在安装 v$LATEST…"
    rm -rf "$WORK/pkg"
    mkdir -p "$WORK/pkg"
    tar -xzf "$PKG" -C "$WORK/pkg" || fail "安装包解压失败"
    PKG_ROOT="$WORK/pkg/patch-manager-$LATEST"
    if [ ! -f "$PKG_ROOT/SHA256SUMS" ]; then
        PKG_ROOT="$(find "$WORK/pkg" -maxdepth 1 -mindepth 1 -type d | head -n 1)"
    fi
    [ -n "${PKG_ROOT:-}" ] && [ -f "$PKG_ROOT/SHA256SUMS" ] || fail "安装包结构错误"
    (cd "$PKG_ROOT" && sha256sum -c SHA256SUMS >/dev/null) || fail "包内文件校验失败"
    [ -f "$PKG_ROOT/bin/patchmanagerd" ] && [ -f "$PKG_ROOT/install.sh" ] || fail "安装包缺少必要文件"

    BK="$WORK/backup"
    rm -rf "$BK"
    mkdir -p "$BK"
    for item in bin scripts webapp SHA256SUMS; do
        [ -e "$HOME_DIR/$item" ] && cp -a "$HOME_DIR/$item" "$BK/"
    done

    if ! DEST="$HOME_DIR" sh "$PKG_ROOT/install.sh" --no-start >/dev/null 2>&1; then
        restore_backup "$BK"
        fail "安装失败，已恢复旧版本"
    fi

    CAR_HOME=/var/wany/patchmanager
    if [ "$HOME_DIR" = "$CAR_HOME" ] && [ -d /usr/tesla/UI/assets/web-apps ]; then
        sh "$HOME_DIR/scripts/registerIcon.sh" --no-restart >/dev/null 2>&1 || true
        write_status restarting "更新完成，正在重启 patch管理器…"
        if ! sh "$HOME_DIR/scripts/start.sh" >/dev/null 2>&1; then
            restore_backup "$BK"
            sh "$HOME_DIR/scripts/start.sh" >/dev/null 2>&1 || true
            fail "重启失败，已恢复旧版本"
        fi
    fi

    write_status done "已更新到 v$LATEST"
    echo "update ok: current=$CURRENT latest=$LATEST"
}

case "${1:-}" in
    check) do_check ;;
    apply) do_apply ;;
    *) echo "usage: $0 check|apply" >&2; exit 2 ;;
esac
