/* tls_patch.c — 「红绿灯和停车标志」 9个补丁（GUI 4 + VAPI 5）的读取 / 写入与回读 */
#include "tls_patch.h"
#include "common/patch_path.h"
#include "common/patch_io.h"
#include "patch_mount.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const char *const TLS_PATCH_FILE_GUI = "libQtCarGUI.so.1.0.0";
const char *const TLS_PATCH_FILE_VAPI = "libQtCarVAPI.so.1.0.0";

const TlsPatchDef TLS_PATCH_DEFS[TLS_PATCH_COUNT] = {
    {
        "01", "开放FSD停控能力", "TLSSC::hasFSDStopsControl（GUI）",
        "GUI：入口 → mov al,1; ret; nop×2",
        63987968L, 6, "55534883ec28", "b001c3909090", TLS_PATCH_FILE_GUI
    },
    {
        "02", "允许执行自动停控", "TLSSC::isFSDStopsControlAllowed（GUI）",
        "GUI：入口 → mov al,1; ret",
        63988320L, 4, "4883ec08", "b001c390", TLS_PATCH_FILE_GUI
    },
    {
        "03", "停止点位视为已批准", "TLSSC::isStopsLocationApproved（GUI）",
        "GUI：入口 → mov al,1; ret",
        63957536L, 4, "4883ec08", "b001c390", TLS_PATCH_FILE_GUI
    },
    {
        "04", "开放停车点地图数据", "TLSSC::hasFSDStopsMaps（GUI）",
        "GUI：入口 → mov al,1; ret; nop×2",
        63855664L, 6, "55534883ec28", "b001c3909090", TLS_PATCH_FILE_GUI
    },
    {
        "05", "放行国家/地区码白名单", "TLSSC::isStopsApprovedCountryCode（VAPI）",
        "VAPI：入口 → mov al,1; ret; nop×4",
        7565216L, 8, "415455534883ec20", "b001c39090909090", TLS_PATCH_FILE_VAPI
    },
    {
        "06", "开放FSD停控能力", "TLSSC::hasFSDStopsControl（VAPI）",
        "VAPI：入口 → mov al,1; ret; nop×2",
        7697920L, 6, "55534883ec28", "b001c3909090", TLS_PATCH_FILE_VAPI
    },
    {
        "07", "开放停车点地图数据", "TLSSC::hasFSDStopsMaps（VAPI）",
        "VAPI：入口 → mov al,1; ret; nop×2",
        7565616L, 6, "55534883ec28", "b001c3909090", TLS_PATCH_FILE_VAPI
    },
    {
        "08", "停止点位视为已批准", "TLSSC::isStopsLocationApproved（VAPI）",
        "VAPI：入口 → mov al,1; ret",
        7667488L, 4, "4883ec08", "b001c390", TLS_PATCH_FILE_VAPI
    },
    {
        "09", "允许执行自动停控", "TLSSC::isFSDStopsControlAllowed（VAPI）",
        "VAPI：入口 → mov al,1; ret",
        7698272L, 4, "4883ec08", "b001c390", TLS_PATCH_FILE_VAPI
    }
};

const char *tls_patch_path(void)
{
    return patch_path_gui();
}

/* 按补丁文件名解析路径：GUI 共用 libQtCarGUI，VAPI 用 env 或 patch 目录 */
const char *tls_patch_path_for(const char *file_name)
{
    if (!file_name || strcmp(file_name, TLS_PATCH_FILE_GUI) == 0)
        return patch_path_gui();
    return patch_path_named("PATCHMANAGER_VAPI_PATCH_FILE", file_name);
}

int tls_patch_read_item(TlsPatches *tp, int idx)
{
    if (!tp || idx < 0 || idx >= TLS_PATCH_COUNT) return -1;
    TlsPatchItem *it = &tp->items[idx];
    const TlsPatchDef *d = &TLS_PATCH_DEFS[idx];
    memset(it, 0, sizeof *it);
    it->state = -1;

    const char *path = tls_patch_path_for(d->file);
    if (!patch_file_exists(path)) {
        it->ok = 0;
        snprintf(it->err, sizeof it->err, "补丁文件不存在：%.100s", path);
        return -1;
    }
    int len = d->len;
    if (len < 1 || len > 16) len = 4;
    if (patch_read_hex(path, d->offset, len, it->code, sizeof it->code,
                       it->err, sizeof it->err) != 0) {
        it->ok = 0;
        return -1;
    }
    it->ok = 1;
    it->state = patch_code_state(it->code, d->orig, d->applied);
    return 0;
}

int tls_patch_read_all(TlsPatches *tp)
{
    if (!tp) return -1;
    memset(tp, 0, sizeof *tp);
    for (int i = 0; i < TLS_PATCH_COUNT; i++) {
        tls_patch_read_item(tp, i);
        if (tp->items[i].state == 1) tp->on_n++;
        if (tp->items[i].state != 0 && tp->items[i].state != 1) tp->unknown_n++;
    }
    return 0;
}

int tls_patch_set_item(TlsPatches *tp, int idx, int on)
{
    if (!tp || idx < 0 || idx >= TLS_PATCH_COUNT) return -1;
    const TlsPatchDef *d = &TLS_PATCH_DEFS[idx];
    unsigned char bytes[16];
    const char *code = on ? d->applied : d->orig;
    int len = d->len;
    if (len < 1 || len > 16) len = 4;
    if (patch_parse_hex(code, len, bytes, 16) != 0) {
        tls_patch_read_all(tp);
        snprintf(tp->items[idx].err, sizeof tp->items[idx].err, "机器码配置格式错误：%s", code);
        return -1;
    }
    const char *path = tls_patch_path_for(d->file);
    char msg[160];
    if (patch_write_block(path, d->offset, bytes, len, msg, sizeof msg) != 0) {
        tls_patch_read_all(tp);
        snprintf(tp->items[idx].err, sizeof tp->items[idx].err, "%s", msg);
        return -1;
    }
    tls_patch_read_all(tp);
    TlsPatchItem *after = &tp->items[idx];
    if (after->state != (on ? 1 : 0)) {
        snprintf(after->err, sizeof after->err, "写入后回读不一致（当前机器码 %s）",
                 after->ok ? after->code : "读取失败");
        return -1;
    }
    return 0;
}
