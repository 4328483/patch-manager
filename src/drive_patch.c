/* drive_patch.c — 「驾驶动态」P06 / P10 共 2 个补丁的读取 / 写入与回读 */
#include "drive_patch.h"
#include "common/patch_path.h"
#include "common/patch_io.h"

#include <stdio.h>
#include <string.h>

const char *const DRIVE_PATCH_FILE_NAME = "libQtCarGUI.so.1.0.0";

const DrivePatchDef DRIVE_PATCH_DEFS[DRIVE_PATCH_COUNT] = {
    {
        "01", "牵引力控制滑块", "VehicleUtils::hasTractionControlSlider",
        "入口 → mov eax,1; ret; nop×2（驾驶/动态设置出现牵引力控制滑块）",
        1,
        {
            { 63938864L, 5, "4883ec08e8", "b001c39090" }
        }
    },
    {
        "02", "加速模式显示三档", "switchLabels（强制进性能分支 + 强制出三档）",
        "强制进性能分支 0f8593000000 → e99400000090；强制出三档 7579 → eb79（两处一起开关）",
        2,
        {
            { 66724871L, 6, "0f85a3000000", "e9a400000090" },
            { 66725080L, 2, "7579", "eb79" }
        }
    }
};

const char *drive_patch_path(void)
{
    return patch_path_gui();
}

int drive_patch_read_item(DrivePatches *fp, int idx)
{
    if (!fp || idx < 0 || idx >= DRIVE_PATCH_COUNT) return -1;
    DrivePatchItem *it = &fp->items[idx];
    const DrivePatchDef *d = &DRIVE_PATCH_DEFS[idx];
    memset(it, 0, sizeof *it);
    it->state = -1;

    const char *path = drive_patch_path();
    if (!patch_file_exists(path)) {
        it->ok = 0;
        snprintf(it->err, sizeof it->err, "补丁文件不存在：%.100s", path);
        return -1;
    }
    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > DRIVE_MAX_WRITES) nw = DRIVE_MAX_WRITES;

    int all_orig = 1, all_applied = 1;
    size_t pos = 0;
    it->code[0] = 0;
    for (int i = 0; i < nw; i++) {
        const DrivePatchWrite *w = &d->w[i];
        int len = w->len;
        if (len < 1 || len > 16) len = 6;
        char one[40], rerr[160];
        if (patch_read_hex(path, w->offset, len, one, sizeof one, rerr, sizeof rerr) != 0) {
            it->ok = 0;
            snprintf(it->err, sizeof it->err, "第 %d 处%s", i + 1, rerr);
            return -1;
        }
        if (pos && pos + 3 < sizeof it->code) {
            memcpy(it->code + pos, " / ", 3);
            pos += 3;
        }
        size_t ol = strlen(one);
        if (pos + ol + 1 >= sizeof it->code) ol = sizeof it->code - pos - 1;
        memcpy(it->code + pos, one, ol);
        pos += ol;
        it->code[pos] = 0;
        if (strcmp(one, w->orig) != 0) all_orig = 0;
        if (strcmp(one, w->applied) != 0) all_applied = 0;
    }
    it->ok = 1;
    if (all_orig) it->state = 0;
    else if (all_applied) it->state = 1;
    else it->state = -1;
    return 0;
}

int drive_patch_read_all(DrivePatches *fp)
{
    if (!fp) return -1;
    memset(fp, 0, sizeof *fp);
    for (int i = 0; i < DRIVE_PATCH_COUNT; i++) {
        drive_patch_read_item(fp, i);
        if (fp->items[i].state == 1) fp->on_n++;
        if (fp->items[i].state != 0 && fp->items[i].state != 1) fp->unknown_n++;
    }
    return 0;
}

int drive_patch_set_item(DrivePatches *fp, int idx, int on)
{
    if (!fp || idx < 0 || idx >= DRIVE_PATCH_COUNT) return -1;
    const DrivePatchDef *d = &DRIVE_PATCH_DEFS[idx];
    const char *path = drive_patch_path();

    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > DRIVE_MAX_WRITES) nw = DRIVE_MAX_WRITES;

    int fail = 0;
    char fail_msg[256] = "";
    for (int i = 0; i < nw; i++) {
        const DrivePatchWrite *w = &d->w[i];
        unsigned char bytes[16];
        const char *code = on ? w->applied : w->orig;
        int len = w->len;
        if (len < 1 || len > 16) len = 6;
        if (patch_parse_hex(code, len, bytes, 16) != 0) {
            snprintf(fail_msg, sizeof fail_msg, "机器码配置格式错误：%s", code);
            fail = 1;
            break;
        }
        char werr[160];
        if (patch_write_block(path, w->offset, bytes, len, werr, sizeof werr) != 0) {
            snprintf(fail_msg, sizeof fail_msg, "第 %d 处%s", i + 1, werr);
            fail = 1;
            break;
        }
    }

    drive_patch_read_all(fp);
    DrivePatchItem *after = &fp->items[idx];
    if (fail) {
        snprintf(after->err, sizeof after->err, "%s", fail_msg);
        return -1;
    }
    if (after->state != (on ? 1 : 0)) {
        snprintf(after->err, sizeof after->err, "写入后回读不一致（当前机器码 %s）",
                 after->ok ? after->code : "读取失败");
        return -1;
    }
    return 0;
}
