/* ap_patch.c — 「辅助驾驶」补丁的读取 / 写入与回读 */
#include "ap_patch.h"
#include "common/patch_path.h"
#include "common/patch_io.h"

#include <stdio.h>
#include <string.h>

const char *const AP_PATCH_FILE_NAME = "libQtCarGUI.so.1.0.0";
const char *const AP_PATCH_FILE_VAPI = "libQtCarVAPI.so.1.0.0";

const ApPatchDef AP_PATCH_DEFS[AP_PATCH_COUNT] = {
    {
        "01", "智能召唤距离 1000m", "智能召唤",
        "Type14 字段与 GUI 输出全部强制 1000.0f（LeashTravel / LeashProximity）",
        4,
        {
            { 47448929L, 18, "c5f857c06685c90f85b2010000c5fa114318",
              "c7431800007a449090909090909090909090", "libQtCarGUI.so.1.0.0" },
            { 47448961L, 18, "c5f857c06685c90f8582010000c5fa11431c",
              "c7431c00007a449090909090909090909090", "libQtCarGUI.so.1.0.0" },
            { 47434161L, 21, "c5f157c94889dfc5f25a45184c89eec5fb11442428",
              "48b80000000000408f4048894424284889df4c89ee", "libQtCarGUI.so.1.0.0" },
            { 47434213L, 21, "c5e957d24889dfc5ea5a451c4c89eec5fb11442428",
              "48b80000000000408f4048894424284889df4c89ee", "libQtCarGUI.so.1.0.0" }
        }
    },
    {
        "02", "解除界面限制（AP 仍需真实系带）", "AutoparkManager · AutoparkControlsView",
        "仅解除 GUI 自动泊车门控；AP 仍判定真实安全带，需系好或插安全插片才能开始",
        5,
        {
            { 37831460L, 2, "74a1", "9090", "libQtCarGUI.so.1.0.0" },
            { 37831786L, 2, "7524", "eb24", "libQtCarGUI.so.1.0.0" },
            { 37835904L, 2, "746e", "9090", "libQtCarGUI.so.1.0.0" },
            { 37910090L, 6, "0f85b0020000", "e9b102000090", "libQtCarGUI.so.1.0.0" },
            { 37840039L, 2, "7737", "9090", "libQtCarGUI.so.1.0.0" }
        }
    },
    {
        "03", "自动换挡", "VehicleUtils::isSmartShiftAllowed · isAutoshiftDriveReverseAllowed",
        "GUI + VAPI 各 2 处恒允许自动换挡（需重启 QtCar 与 qtcar-vehicle）",
        4,
        {
            { 63850464L, 4, "4883ec08", "b001c390", "libQtCarGUI.so.1.0.0" },
            { 63850512L, 4, "55534883", "b001c390", "libQtCarGUI.so.1.0.0" },
            { 7560416L, 4, "4883ec08", "b001c390", "libQtCarVAPI.so.1.0.0" },
            { 7560464L, 4, "55534883", "b001c390", "libQtCarVAPI.so.1.0.0" }
        }
    },
    {
        "04", "AP 速度限制", "GpsVehicleSpeedMessage · AutopilotControlMessage",
        "VAPI：放开 AP 速度限制（需重启 qtcar-vehicle）",
        2,
        {
            { 7897235L, 3, "83e07f", "83c880", "libQtCarVAPI.so.1.0.0" },
            { 7901953L, 3, "83e001", "31c090", "libQtCarVAPI.so.1.0.0" }
        }
    }
};

const char *ap_patch_path(void)
{
    return patch_path_gui();
}

/* 按补丁文件名解析路径：GUI 共用 libQtCarGUI，VAPI 用 env 或 patch 目录 */
const char *ap_patch_path_for(const char *file_name)
{
    if (!file_name || strcmp(file_name, AP_PATCH_FILE_NAME) == 0)
        return patch_path_gui();
    return patch_path_named("PATCHMANAGER_VAPI_PATCH_FILE", file_name);
}

int ap_patch_read_item(ApPatches *fp, int idx)
{
    if (!fp || idx < 0 || idx >= AP_PATCH_COUNT) return -1;
    ApPatchItem *it = &fp->items[idx];
    const ApPatchDef *d = &AP_PATCH_DEFS[idx];
    memset(it, 0, sizeof *it);
    it->state = -1;

    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > AP_MAX_WRITES) nw = AP_MAX_WRITES;

    /* 页面读取前先确认涉及的补丁文件都存在，缺文件直接跳过读取 */
    for (int i = 0; i < nw; i++) {
        const char *path = ap_patch_path_for(d->w[i].file);
        if (!patch_file_exists(path)) {
            it->ok = 0;
            snprintf(it->err, sizeof it->err, "补丁文件不存在：%.100s", path);
            return -1;
        }
    }

    int all_orig = 1, all_applied = 1;
    size_t pos = 0;
    it->code[0] = 0;
    for (int i = 0; i < nw; i++) {
        const ApPatchWrite *w = &d->w[i];
        const char *path = ap_patch_path_for(w->file);
        int len = w->len;
        if (len < 1 || len > 32) len = 6;
        char one[80], rerr[160];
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

int ap_patch_read_all(ApPatches *fp)
{
    if (!fp) return -1;
    memset(fp, 0, sizeof *fp);
    for (int i = 0; i < AP_PATCH_COUNT; i++) {
        ap_patch_read_item(fp, i);
        if (fp->items[i].state == 1) fp->on_n++;
        if (fp->items[i].state != 0 && fp->items[i].state != 1) fp->unknown_n++;
    }
    return 0;
}

int ap_patch_set_item(ApPatches *fp, int idx, int on)
{
    if (!fp || idx < 0 || idx >= AP_PATCH_COUNT) return -1;
    const ApPatchDef *d = &AP_PATCH_DEFS[idx];

    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > AP_MAX_WRITES) nw = AP_MAX_WRITES;

    int fail = 0;
    char fail_msg[256] = "";
    for (int i = 0; i < nw; i++) {
        const ApPatchWrite *w = &d->w[i];
        const char *path = ap_patch_path_for(w->file);
        unsigned char bytes[32];
        const char *code = on ? w->applied : w->orig;
        int len = w->len;
        if (len < 1 || len > 32) len = 6;
        if (patch_parse_hex(code, len, bytes, 32) != 0) {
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

    ap_patch_read_all(fp);
    ApPatchItem *after = &fp->items[idx];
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
