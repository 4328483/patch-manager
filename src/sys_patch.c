/* sys_patch.c — 「系统功能」补丁的读取 / 写入与回读（Utils / GUI / VAPI / QtCarServer） */
#include "sys_patch.h"
#include "patch_mount.h"
#include "common/patch_path.h"
#include "common/patch_io.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const char *const SYS_PATCH_FILE_NAME = SYS_PATCH_FILE_UTILS;

const SysPatchDef SYS_PATCH_DEFS[SYS_PATCH_COUNT] = {
    {
        "01", "配置变化后不自动重启", "比如用了模块开启EAP不会在重启",
        "比较分支 je → 强制跳转进入抑制重启分支（不再退出重启 GUI）",
        1,
        {
            { 4704979L, 6, "0f84b7040000", "e94803000090", SYS_PATCH_FILE_UTILS }
        }
    },
    {
        "02", "远程摄像头访问", "VehicleUtils（GUI / VAPI / QtCarServer）",
        "解除 CN 地区排除，放行摄像头相关能力判断（3 个文件共 15 处）",
        15,
        {
            /* libQtCarGUI.so.1.0.0 */
            { 63903152L, 6, "55534883ec28", "b001c3909090", SYS_PATCH_FILE_GUI },
            { 63858263L, 2, "7527", "eb27", SYS_PATCH_FILE_GUI },
            { 63903552L, 3, "415653", "b001c3", SYS_PATCH_FILE_GUI },
            { 63903760L, 6, "55534883ec38", "b001c3909090", SYS_PATCH_FILE_GUI },
            { 63858336L, 6, "55534883ec38", "b001c3909090", SYS_PATCH_FILE_GUI },
            /* libQtCarVAPI.so.1.0.0 */
            { 7613104L, 6, "55534883ec28", "b001c3909090", SYS_PATCH_FILE_VAPI },
            { 7568215L, 2, "7527", "eb27", SYS_PATCH_FILE_VAPI },
            { 7613504L, 3, "415653", "b001c3", SYS_PATCH_FILE_VAPI },
            { 7613712L, 6, "55534883ec38", "b001c3909090", SYS_PATCH_FILE_VAPI },
            { 7568288L, 6, "55534883ec38", "b001c3909090", SYS_PATCH_FILE_VAPI },
            /* QtCarServer */
            { 12733312L, 6, "55534883ec28", "b001c3909090", SYS_PATCH_FILE_SERVER },
            { 12733840L, 6, "415455534883", "b001c3909090", SYS_PATCH_FILE_SERVER },
            { 12734096L, 6, "5553488d3507", "b001c3909090", SYS_PATCH_FILE_SERVER },
            { 12682871L, 2, "7527", "eb27", SYS_PATCH_FILE_SERVER },
            { 12683120L, 6, "5553488d35e7", "b001c3909090", SYS_PATCH_FILE_SERVER }
        }
    },
    {
        "03", "喷漆车间自定义车膜", "ColorizerEditingView（GUI 3 处）",
        "解除中国区拦截，恢复内部 wraps 与 U 盘 Wraps 自定义车膜按钮加载",
        3,
        {
            /* 文件内偏移（虚拟地址 - 0x1000） */
            { 68471754L, 2, "7414", "eb14", SYS_PATCH_FILE_GUI }, /* updateCopiedSkinBtns */
            { 68472423L, 2, "7407", "eb07", SYS_PATCH_FILE_GUI }, /* onCachedFileChanged */
            { 68474455L, 2, "7407", "eb07", SYS_PATCH_FILE_GUI }  /* onUsbAssetLoaded */
        }
    }
};

const char *sys_patch_path_for(const char *file_name)
{
    if (!file_name || strcmp(file_name, SYS_PATCH_FILE_UTILS) == 0)
        return patch_path_named("PATCHMANAGER_UTILS_PATCH_FILE", SYS_PATCH_FILE_UTILS);
    if (strcmp(file_name, SYS_PATCH_FILE_GUI) == 0)
        return patch_path_gui();
    if (strcmp(file_name, SYS_PATCH_FILE_VAPI) == 0)
        return patch_path_named("PATCHMANAGER_VAPI_PATCH_FILE", SYS_PATCH_FILE_VAPI);
    if (strcmp(file_name, SYS_PATCH_FILE_SERVER) == 0)
        return patch_path_named("PATCHMANAGER_SERVER_PATCH_FILE", SYS_PATCH_FILE_SERVER);
    return patch_path_named(NULL, file_name);
}

const char *sys_patch_path(void)
{
    return sys_patch_path_for(SYS_PATCH_FILE_UTILS);
}

static int sys_write_len(const SysPatchWrite *w)
{
    int len = w ? w->len : 0;
    if (len < 1 || len > 16) len = 4;
    return len;
}

int sys_patch_read_item(SysPatches *sp, int idx)
{
    if (!sp || idx < 0 || idx >= SYS_PATCH_COUNT) return -1;
    SysPatchItem *it = &sp->items[idx];
    const SysPatchDef *d = &SYS_PATCH_DEFS[idx];
    memset(it, 0, sizeof *it);
    it->state = -1;

    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > SYS_MAX_WRITES) nw = SYS_MAX_WRITES;
    it->write_n = nw;

    for (int k = 0; k < nw; k++) {
        const SysPatchWrite *w = &d->w[k];
        const char *path = sys_patch_path_for(w->file);
        if (!patch_file_exists(path)) {
            it->ok = 0;
            snprintf(it->err, sizeof it->err, "补丁文件不存在：%.100s", path);
            return -1;
        }
        int len = sys_write_len(w);
        char code[40];
        if (patch_read_hex(path, w->offset, len, code, sizeof code,
                           it->err, sizeof it->err) != 0) {
            it->ok = 0;
            return -1;
        }
        int st = patch_code_state(code, w->orig, w->applied);
        if (st == 1) it->applied_n++;
        else if (st == 0) it->orig_n++;
        else it->bad_n++;
        if (k == 0 || (st < 0 && it->code[0] == 0))
            snprintf(it->code, sizeof it->code, "%s", code);
    }

    it->ok = 1;
    if (it->applied_n == nw && it->bad_n == 0) {
        it->state = 1;
    } else if (it->orig_n == nw && it->bad_n == 0) {
        it->state = 0;
    } else {
        it->state = -1;
        snprintf(it->err, sizeof it->err, "%d 处中 %d 处补丁值、%d 处原厂值、%d 处异常",
                 nw, it->applied_n, it->orig_n, it->bad_n);
    }
    return 0;
}

int sys_patch_read_all(SysPatches *sp)
{
    if (!sp) return -1;
    memset(sp, 0, sizeof *sp);
    for (int i = 0; i < SYS_PATCH_COUNT; i++) {
        sys_patch_read_item(sp, i);
        if (sp->items[i].state == 1) sp->on_n++;
        if (sp->items[i].state != 0 && sp->items[i].state != 1) sp->unknown_n++;
    }
    return 0;
}

int sys_patch_set_item(SysPatches *sp, int idx, int on)
{
    if (!sp || idx < 0 || idx >= SYS_PATCH_COUNT) return -1;
    const SysPatchDef *d = &SYS_PATCH_DEFS[idx];
    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > SYS_MAX_WRITES) nw = SYS_MAX_WRITES;

    unsigned char bytes[SYS_MAX_WRITES][16];
    int lens[SYS_MAX_WRITES];
    for (int k = 0; k < nw; k++) {
        const SysPatchWrite *w = &d->w[k];
        const char *path = sys_patch_path_for(w->file);
        if (!patch_file_exists(path)) {
            sys_patch_read_all(sp);
            snprintf(sp->items[idx].err, sizeof sp->items[idx].err,
                     "补丁文件不存在：%.100s", path);
            return -1;
        }
        lens[k] = sys_write_len(w);
        const char *code = on ? w->applied : w->orig;
        if (patch_parse_hex(code, lens[k], bytes[k], 16) != 0) {
            sys_patch_read_all(sp);
            snprintf(sp->items[idx].err, sizeof sp->items[idx].err,
                     "机器码配置格式错误：%s", code);
            return -1;
        }
    }

    int done = 0;
    for (int k = 0; k < nw; k++) {
        const SysPatchWrite *w = &d->w[k];
        const char *path = sys_patch_path_for(w->file);
        char msg[160];
        if (patch_write_block(path, w->offset, bytes[k], lens[k], msg, sizeof msg) != 0) {
            /* 回滚已经写入的点，避免多文件补丁只改了一部分 */
            for (int j = done - 1; j >= 0; j--) {
                const SysPatchWrite *rw = &d->w[j];
                int rlen = sys_write_len(rw);
                unsigned char rb[16];
                const char *rpath = sys_patch_path_for(rw->file);
                const char *rcode = on ? rw->orig : rw->applied;
                if (patch_parse_hex(rcode, rlen, rb, 16) == 0) {
                    char rmsg[160];
                    (void)patch_write_block(rpath, rw->offset, rb, rlen,
                                            rmsg, sizeof rmsg);
                }
            }
            sys_patch_read_all(sp);
            snprintf(sp->items[idx].err, sizeof sp->items[idx].err,
                     "写入失败（%s）：%.100s", w->file, msg);
            return -1;
        }
        done++;
    }

    sys_patch_read_all(sp);
    SysPatchItem *after = &sp->items[idx];
    if (after->state != (on ? 1 : 0)) {
        if (!after->err[0])
            snprintf(after->err, sizeof after->err,
                     "写入后回读不一致（%d 补丁 / %d 原厂 / %d 异常）",
                     after->applied_n, after->orig_n, after->bad_n);
        return -1;
    }
    return 0;
}
