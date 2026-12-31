/* personal_patch.c — 「个性功能」6 个补丁的读取 / 写入与回读 */
#include "personal_patch.h"
#include "common/patch_path.h"
#include "common/patch_io.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const PersonalPatchDef PERSONAL_PATCH_DEFS[PERSONAL_PATCH_COUNT] = {
    {
        "01", "副驾驶出风口关闭", "VehicleUtils::supportsVentShutoff",
        "空调界面出现副驾出风开关（需重启 QtCar）",
        1,
        {
            { 63931344L, 5, "e92ba860fe", "b001c39090" }
        }
    },
    {
        "02", "车辆欢迎动画", "VehicleUtils::supportsVehicleIntro()",
        "开启后 车辆 - 显示 - 动画标识 - 开关可见（需重启 QtCar）",
        1,
        {
            { 63828496L, 4, "55534883", "b001c390" }
        }
    },
    {
        "03", "前雾灯开关许可", "VehicleUtils::frontFogLightsAllowed",
        "前雾灯功能许可恒通过（需重启 QtCar）",
        1,
        {
            { 63836032L, 4, "41564155", "b001c390" }
        }
    },
    {
        "04", "前雾灯按钮显示", "FogLightsContainer 构造 · hasFrontFog 检查",
        "跳过 hasFrontFogLights 检查，前雾灯按钮可见（需重启 QtCar）",
        1,
        {
            { 66641608L, 6, "0f84a2010000", "909090909090" }
        }
    },
    {
        "05", "前雾灯车型检测", "VehicleUtils::hasFrontFogLights",
        "识别车辆带前雾灯（需重启 QtCar）",
        1,
        {
            { 63835616L, 4, "55534883", "b001c390" }
        }
    },
    {
        "06", "个性喇叭", "驻车/挡位限制 · 行人警示音 · 换档不停声",
        "驻车/许可判定恒通过、换档停声分支跳过、按钮不限挡位",
        8,
        {
            { 48190834L, 5, "e8690956ff", "b001909090" },
            { 48190971L, 5, "e8e00856ff", "b001909090" },
            { 48190993L, 5, "e8ca0856ff", "b001909090" },
            { 48191269L, 5, "e8b60756ff", "b001909090" },
            { 48192264L, 5, "e8d30356ff", "b001909090" },
            { 48192517L, 5, "e8d61456ff", "b001909090" },
            { 48157650L, 2, "756c", "9090" },
            { 48157664L, 5, "e8fb8a56ff", "b001909090" }
        }
    }
};

int personal_patch_read_item(PersonalPatches *wp, int idx)
{
    if (!wp || idx < 0 || idx >= PERSONAL_PATCH_COUNT) return -1;
    PersonalPatchItem *it = &wp->items[idx];
    const PersonalPatchDef *d = &PERSONAL_PATCH_DEFS[idx];
    memset(it, 0, sizeof *it);
    it->state = -1;

    const char *path = patch_path_gui();
    if (!patch_file_exists(path)) {
        it->ok = 0;
        snprintf(it->err, sizeof it->err, "补丁文件不存在：%.100s", path);
        return -1;
    }

    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > PERSONAL_MAX_WRITES) nw = PERSONAL_MAX_WRITES;

    int all_orig = 1, all_applied = 1;
    size_t pos = 0;
    it->code[0] = 0;
    for (int i = 0; i < nw; i++) {
        const PersonalPatchWrite *w = &d->w[i];
        int len = w->len;
        if (len < 1 || len > 32) len = 4;
        char one[80], rerr[160];
        if (patch_read_hex(path, w->offset, len, one, sizeof one,
                           rerr, sizeof rerr) != 0) {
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

int personal_patch_read_all(PersonalPatches *wp)
{
    if (!wp) return -1;
    memset(wp, 0, sizeof *wp);
    for (int i = 0; i < PERSONAL_PATCH_COUNT; i++) {
        personal_patch_read_item(wp, i);
        if (wp->items[i].state == 1) wp->on_n++;
        if (wp->items[i].state != 0 && wp->items[i].state != 1) wp->unknown_n++;
    }
    return 0;
}

int personal_patch_set_item(PersonalPatches *wp, int idx, int on)
{
    if (!wp || idx < 0 || idx >= PERSONAL_PATCH_COUNT) return -1;
    const PersonalPatchDef *d = &PERSONAL_PATCH_DEFS[idx];

    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > PERSONAL_MAX_WRITES) nw = PERSONAL_MAX_WRITES;

    int fail = 0;
    char fail_msg[256] = "";
    for (int i = 0; i < nw; i++) {
        const PersonalPatchWrite *w = &d->w[i];
        unsigned char bytes[32];
        const char *code = on ? w->applied : w->orig;
        int len = w->len;
        if (len < 1 || len > 32) len = 4;
        if (patch_parse_hex(code, len, bytes, 32) != 0) {
            snprintf(fail_msg, sizeof fail_msg, "机器码配置格式错误：%s", code);
            fail = 1;
            break;
        }
        char werr[160];
        if (patch_write_block(patch_path_gui(), w->offset, bytes, len, werr, sizeof werr) != 0) {
            snprintf(fail_msg, sizeof fail_msg, "第 %d 处%s", i + 1, werr);
            fail = 1;
            break;
        }
    }

    personal_patch_read_all(wp);
    PersonalPatchItem *after = &wp->items[idx];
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