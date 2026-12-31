/* ota_patch.c — 「OTA屏蔽与弹窗」4 个补丁的读取 / 写入与回读 */
#include "ota_patch.h"
#include "common/patch_path.h"
#include "common/patch_io.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

const char *const OTA_PATCH_FILE_NAME = "libQtCarGUI.so.1.0.0";

const OtaPatchDef OTA_PATCH_DEFS[OTA_PATCH_COUNT] = {
    {
        "01",
        "关闭 OTA 更新检查",
        "SoftwareInstallPopup::canUpdate()",
        "xor eax,eax; ret; nop（返回 0 = 拒绝更新，唯一门控点）",
        40050928L, 4, "41564155", "31c0c390"
    },
    {
        "02",
        "屏蔽状态栏更新项图标",
        "ScheduleStatusBarItem::updateAvailableChanged()",
        "setne dl → xor edx,edx; nop（状态强制为 0）",
        40703063L, 3, "0f95c2", "31d290"
    },
    {
        "03",
        "屏蔽更新弹窗图标",
        "SoftwareUpdateStatusItem::updateIcon()",
        "setg sil → xor esi,esi（图标状态强制为 0）",
        55241593L, 4, "400f9fc6", "31f69090"
    },
    {
        "04",
        "屏蔽软件更新管理",
        "SoftwareUpdateManager::gearChanged()",
        "ret; nop; nop; nop（整函数直接返回）",
        44666000L, 4, "41554154", "c3909090"
    }
};

const char *ota_patch_path(void)
{
    return patch_path_gui();
}

int ota_patch_read_item(OtaPatches *op, int idx)
{
    if (!op || idx < 0 || idx >= OTA_PATCH_COUNT) return -1;
    OtaPatchItem *it = &op->items[idx];
    const OtaPatchDef *d = &OTA_PATCH_DEFS[idx];
    memset(it, 0, sizeof *it);
    it->state = -1;

    const char *path = ota_patch_path();
    if (!patch_file_exists(path)) {
        it->ok = 0;
        snprintf(it->err, sizeof it->err, "补丁文件不存在：%.100s", path);
        return -1;
    }
    int len = d->len;
    if (len < 1 || len > 8) len = 4;
    if (patch_read_hex(path, d->offset, len, it->code, sizeof it->code,
                       it->err, sizeof it->err) != 0) {
        it->ok = 0;
        return -1;
    }
    it->ok = 1;
    it->state = patch_code_state(it->code, d->orig, d->applied);
    return 0;
}

int ota_patch_read_all(OtaPatches *op)
{
    if (!op) return -1;
    memset(op, 0, sizeof *op);
    for (int i = 0; i < OTA_PATCH_COUNT; i++) {
        ota_patch_read_item(op, i);
        if (op->items[i].state == 1) op->on_n++;
        if (op->items[i].state != 0 && op->items[i].state != 1) op->unknown_n++;
    }
    return 0;
}

int ota_patch_set_item(OtaPatches *op, int idx, int on)
{
    if (!op || idx < 0 || idx >= OTA_PATCH_COUNT) return -1;
    const OtaPatchDef *d = &OTA_PATCH_DEFS[idx];
    unsigned char bytes[32];
    const char *code = on ? d->applied : d->orig;
    int len = d->len;
    if (len < 1 || len > 8) len = 4;
    if (patch_parse_hex(code, len, bytes, 8) != 0) {
        ota_patch_read_all(op);
        snprintf(op->items[idx].err, sizeof op->items[idx].err, "机器码配置格式错误：%s", code);
        return -1;
    }
    const char *path = ota_patch_path();
    char msg[160];
    if (patch_write_block(path, d->offset, bytes, len, msg, sizeof msg) != 0) {
        ota_patch_read_all(op);
        snprintf(op->items[idx].err, sizeof op->items[idx].err, "%s", msg);
        return -1;
    }
    ota_patch_read_all(op);
    OtaPatchItem *after = &op->items[idx];
    if (after->state != (on ? 1 : 0)) {
        snprintf(after->err, sizeof after->err, "写入后回读不一致（当前机器码 %s）",
                 after->ok ? after->code : "读取失败");
        return -1;
    }
    return 0;
}
