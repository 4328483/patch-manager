/* fsd_ctrl_patch.c — 「FSD控制权」12 个独立开关的读取 / 写入与回读（每个开关 GUI + VAPI 2 处） */
#include "fsd_ctrl_patch.h"
#include "common/patch_path.h"
#include "common/patch_io.h"

#include <stdio.h>
#include <string.h>

const char *const FSD_CTRL_PATCH_FILE_NAME = FSD_CTRL_FILE_GUI;

#define FSD_CTRL_ON "b001c39090"

const FsdCtrlPatchDef FSD_CTRL_PATCH_DEFS[FSD_CTRL_PATCH_COUNT] = {
    {
        "01", "FSD 控制开关", "VehicleUtils::hasFSDControl",
        "入口恒 true（移动 AL,1 后返回）",
        2,
        {
            { 63984896L, 5, "4157415641", FSD_CTRL_ON, FSD_CTRL_FILE_GUI },
            { 7694848L,  5, "4157415641", FSD_CTRL_ON, FSD_CTRL_FILE_VAPI }
        }
    },
    {
        "02", "FSD 批准区域", "VehicleUtils::isCarLocalizedToFsdApprovedRegion",
        "地区判断恒 true，不再限制 FSD 批准区域",
        2,
        {
            { 63970928L, 5, "4155415455", FSD_CTRL_ON, FSD_CTRL_FILE_GUI },
            { 7680880L,  5, "4155415455", FSD_CTRL_ON, FSD_CTRL_FILE_VAPI }
        }
    },
    {
        "03", "FSD 应用可用", "VehicleUtils::hasFsdApp",
        "FSD 应用能力判断恒 true",
        2,
        {
            { 63847264L, 5, "4154555348", FSD_CTRL_ON, FSD_CTRL_FILE_GUI },
            { 7557216L,  5, "4154555348", FSD_CTRL_ON, FSD_CTRL_FILE_VAPI }
        }
    },
    {
        "04", "允许 FSD 控制", "VehicleUtils::allowFSDControl",
        "允许 FSD 控制判断恒 true",
        2,
        {
            { 63994528L, 5, "4883ec08e8", FSD_CTRL_ON, FSD_CTRL_FILE_GUI },
            { 7704480L,  5, "4883ec08e8", FSD_CTRL_ON, FSD_CTRL_FILE_VAPI }
        }
    },
    {
        "05", "允许自动启用 FSD", "VehicleUtils::allowAutoEnableFsd",
        "允许自动启用 FSD 判断恒 true",
        2,
        {
            { 63850112L, 5, "4154555348", FSD_CTRL_ON, FSD_CTRL_FILE_GUI },
            { 7560064L,  5, "4154555348", FSD_CTRL_ON, FSD_CTRL_FILE_VAPI }
        }
    },
    {
        "06", "驻车启动 FSD", "VehicleUtils::hasStartFsdFromPark",
        "驻车启动 FSD 能力判断恒 true",
        2,
        {
            { 63993424L, 5, "4154555348", FSD_CTRL_ON, FSD_CTRL_FILE_GUI },
            { 7703376L,  5, "4154555348", FSD_CTRL_ON, FSD_CTRL_FILE_VAPI }
        }
    },
    {
        "07", "FSD 面板启动", "VehicleUtils::startFsdFromFsdPanelEnabled",
        "从 FSD 面板启动判断恒 true",
        2,
        {
            { 63993856L, 5, "4154555348", FSD_CTRL_ON, FSD_CTRL_FILE_GUI },
            { 7703808L,  5, "4154555348", FSD_CTRL_ON, FSD_CTRL_FILE_VAPI }
        }
    },
    {
        "08", "驻车启动偏好", "VehicleUtils::enableStartFsdFromParkPreference",
        "驻车启动偏好判断恒 true",
        2,
        {
            { 63993696L, 5, "4156534883", FSD_CTRL_ON, FSD_CTRL_FILE_GUI },
            { 7703648L,  5, "4156534883", FSD_CTRL_ON, FSD_CTRL_FILE_VAPI }
        }
    },
    {
        "09", "FSD 目的地行为", "VehicleUtils::hasFsdDestinationBehavior",
        "FSD 目的地行为判断恒 true",
        2,
        {
            { 63994016L, 5, "4155415455", FSD_CTRL_ON, FSD_CTRL_FILE_GUI },
            { 7703968L,  5, "4155415455", FSD_CTRL_ON, FSD_CTRL_FILE_VAPI }
        }
    },
    {
        "10", "DAS 驻车启动", "DasUtils::startFsdFromParkEnabled",
        "DAS 驻车启动判断恒 true",
        2,
        {
            { 47030848L, 5, "4155415455", FSD_CTRL_ON, FSD_CTRL_FILE_GUI },
            { 7970432L,  5, "4155415455", FSD_CTRL_ON, FSD_CTRL_FILE_VAPI }
        }
    },
    {
        "11", "DAS 全自动驾驶", "DasUtils::hasFullSelfDriving",
        "全自动驾驶能力判断恒 true",
        2,
        {
            { 47029488L, 5, "55534883ec", FSD_CTRL_ON, FSD_CTRL_FILE_GUI },
            { 7969072L,  5, "55534883ec", FSD_CTRL_ON, FSD_CTRL_FILE_VAPI }
        }
    },
    {
        "12", "DAS 全自动驾驶启用", "DasUtils::fullSelfDrivingEnabled",
        "全自动驾驶启用判断恒 true",
        2,
        {
            { 47029616L, 5, "55534883ec", FSD_CTRL_ON, FSD_CTRL_FILE_GUI },
            { 7969200L,  5, "55534883ec", FSD_CTRL_ON, FSD_CTRL_FILE_VAPI }
        }
    }
};

const char *fsd_ctrl_patch_path_for(const char *file_name)
{
    if (!file_name || strcmp(file_name, FSD_CTRL_FILE_GUI) == 0)
        return patch_path_gui();
    if (strcmp(file_name, FSD_CTRL_FILE_VAPI) == 0)
        return patch_path_named("PATCHMANAGER_VAPI_PATCH_FILE", FSD_CTRL_FILE_VAPI);
    return patch_path_named(NULL, file_name);
}

const char *fsd_ctrl_patch_path(void)
{
    return fsd_ctrl_patch_path_for(FSD_CTRL_FILE_GUI);
}

static int fsd_ctrl_write_len(const FsdCtrlPatchWrite *w)
{
    int len = w ? w->len : 0;
    if (len < 1 || len > 16) len = 5;
    return len;
}

int fsd_ctrl_patch_read_item(FsdCtrlPatches *fp, int idx)
{
    if (!fp || idx < 0 || idx >= FSD_CTRL_PATCH_COUNT) return -1;
    FsdCtrlPatchItem *it = &fp->items[idx];
    const FsdCtrlPatchDef *d = &FSD_CTRL_PATCH_DEFS[idx];
    memset(it, 0, sizeof *it);
    it->state = -1;

    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > FSD_CTRL_MAX_WRITES) nw = FSD_CTRL_MAX_WRITES;
    it->write_n = nw;

    /* 页面读取前先确认涉及的补丁文件都存在，缺文件直接跳过读取 */
    for (int k = 0; k < nw; k++) {
        const FsdCtrlPatchWrite *w = &d->w[k];
        const char *path = fsd_ctrl_patch_path_for(w->file);
        if (!patch_file_exists(path)) {
            it->ok = 0;
            snprintf(it->err, sizeof it->err, "补丁文件不存在：%.100s", path);
            return -1;
        }
        int len = fsd_ctrl_write_len(w);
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

int fsd_ctrl_patch_read_all(FsdCtrlPatches *fp)
{
    if (!fp) return -1;
    memset(fp, 0, sizeof *fp);
    for (int i = 0; i < FSD_CTRL_PATCH_COUNT; i++) {
        fsd_ctrl_patch_read_item(fp, i);
        if (fp->items[i].state == 1) fp->on_n++;
        if (fp->items[i].state != 0 && fp->items[i].state != 1) fp->unknown_n++;
    }
    return 0;
}

int fsd_ctrl_patch_set_item(FsdCtrlPatches *fp, int idx, int on)
{
    if (!fp || idx < 0 || idx >= FSD_CTRL_PATCH_COUNT) return -1;
    const FsdCtrlPatchDef *d = &FSD_CTRL_PATCH_DEFS[idx];
    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > FSD_CTRL_MAX_WRITES) nw = FSD_CTRL_MAX_WRITES;

    unsigned char bytes[FSD_CTRL_MAX_WRITES][16];
    int lens[FSD_CTRL_MAX_WRITES];
    for (int k = 0; k < nw; k++) {
        const FsdCtrlPatchWrite *w = &d->w[k];
        const char *path = fsd_ctrl_patch_path_for(w->file);
        if (!patch_file_exists(path)) {
            fsd_ctrl_patch_read_all(fp);
            snprintf(fp->items[idx].err, sizeof fp->items[idx].err,
                     "补丁文件不存在：%.100s", path);
            return -1;
        }
        lens[k] = fsd_ctrl_write_len(w);
        const char *code = on ? w->applied : w->orig;
        if (patch_parse_hex(code, lens[k], bytes[k], 16) != 0) {
            fsd_ctrl_patch_read_all(fp);
            snprintf(fp->items[idx].err, sizeof fp->items[idx].err,
                     "机器码配置格式错误：%s", code);
            return -1;
        }
    }

    int done = 0;
    for (int k = 0; k < nw; k++) {
        const FsdCtrlPatchWrite *w = &d->w[k];
        const char *path = fsd_ctrl_patch_path_for(w->file);
        char msg[160];
        if (patch_write_block(path, w->offset, bytes[k], lens[k], msg, sizeof msg) != 0) {
            /* 回滚已经写入的点，避免 GUI / VAPI 只改了一边 */
            for (int j = done - 1; j >= 0; j--) {
                const FsdCtrlPatchWrite *rw = &d->w[j];
                int rlen = fsd_ctrl_write_len(rw);
                unsigned char rb[16];
                const char *rpath = fsd_ctrl_patch_path_for(rw->file);
                const char *rcode = on ? rw->orig : rw->applied;
                if (patch_parse_hex(rcode, rlen, rb, 16) == 0) {
                    char rmsg[160];
                    (void)patch_write_block(rpath, rw->offset, rb, rlen,
                                            rmsg, sizeof rmsg);
                }
            }
            fsd_ctrl_patch_read_all(fp);
            snprintf(fp->items[idx].err, sizeof fp->items[idx].err,
                     "写入失败（%s）：%.100s", w->file, msg);
            return -1;
        }
        done++;
    }

    fsd_ctrl_patch_read_all(fp);
    FsdCtrlPatchItem *after = &fp->items[idx];
    if (after->state != (on ? 1 : 0)) {
        if (!after->err[0])
            snprintf(after->err, sizeof after->err,
                     "写入后回读不一致（%d 补丁 / %d 原厂 / %d 异常）",
                     after->applied_n, after->orig_n, after->bad_n);
        return -1;
    }
    return 0;
}
