/* theater_patch.c — 「行车播放」3 个开关（01 剧场/视频/游戏放行，02 车鱼，03 行驶中允许游戏）的读取 / 写入与回读 */
#include "theater_patch.h"
#include "common/patch_path.h"
#include "common/patch_io.h"
#include "patch_mount.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const char *const THEATER_PATCH_FILE_NAME = "libQtCarGUI.so.1.0.0";
const char *const THEATER_PATCH_FILE_CHROMIUM = "ChromiumWebAppAdapter";

#define W_GUI(off, len, orig, app) { off, len, orig, app, THEATER_PATCH_FILE_NAME }
#define W_CHR(off, len, orig, app) { off, len, orig, app, THEATER_PATCH_FILE_CHROMIUM }

const TheaterPatchDef THEATER_PATCH_DEFS[THEATER_PATCH_COUNT] = {
    {
        "01", "剧场/视频/游戏 放行许可",
        "剧场放行链 10 处 · 视频/游戏启用状态 2 处",
        "12 处同时改写：剧场模式、全挡位/全屏/倒挡、视频窗口与视频/游戏启用状态放行",
        12,
        {
            W_GUI(63841888L, 3, "415653", "b001c3"),
            W_GUI(47276720L, 3, "415455", "b001c3"),
            W_GUI(53520176L, 3, "415653", "b001c3"),
            W_GUI(53520304L, 12, "4156534883ec2864488b0425", "b001c3909090909090909090"),
            W_GUI(53520944L, 4, "41545553", "b001c390"),
            W_GUI(53520432L, 4, "41554154", "b001c390"),
            W_GUI(47330135L, 3, "83e5fe", "909090"),
            W_GUI(47306592L, 2, "4157", "c390"),
            W_GUI(45906416L, 8, "0fb687de080000c3", "b001c39090909090"),
            W_GUI(63842880L, 12, "4156534883ec2864488b0425", "b001c3909090909090909090"),
            W_GUI(53486321L, 4, "40887728", "c6472801"),
            W_GUI(53487323L, 7, "440a70284521ee", "440fb670289090")
        }
    },
    {
        "02", "车鱼视听放行", "ChromiumWebAppAdapter 挡位闸门",
        "入口 → mov sil,1; nop（D 挡放开车鱼视听）",
        1,
        {
            W_CHR(4843117L, 4, "400f94c6", "40b60190")
        }
    },
    {
        "03", "行驶中允许游戏",
        "游戏行驶状态 · 嵌入式游戏窗口 · 前屏入口 · 乘客占用",
        "4 处同时改写：游戏行驶状态、游戏窗口、前屏入口与乘客占用限制放行",
        4,
        {
            W_GUI(42935152L, 6, "55534883ec28", "b801000000c3"),
            W_GUI(46032176L, 6, "55534883ec28", "b801000000c3"),
            W_GUI(41132617L, 6, "0f84e0040000", "909090909090"),
            W_GUI(46058592L, 1, "41", "c3")
        }
    }
};

const char *theater_patch_path(void)
{
    return patch_path_gui();
}

/* 按补丁文件名解析路径：01 用 libQtCarGUI，02 用 ChromiumWebAppAdapter */
const char *theater_patch_path_for(const char *file_name)
{
    if (!file_name || strcmp(file_name, THEATER_PATCH_FILE_NAME) == 0)
        return patch_path_gui();
    return patch_path_named("PATCHMANAGER_CHROMIUM_PATCH_FILE", file_name);
}

int theater_patch_read_item(TheaterPatches *tp, int idx)
{
    if (!tp || idx < 0 || idx >= THEATER_PATCH_COUNT) return -1;
    TheaterPatchItem *it = &tp->items[idx];
    const TheaterPatchDef *d = &THEATER_PATCH_DEFS[idx];
    memset(it, 0, sizeof *it);
    it->state = -1;

    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > THEATER_MAX_WRITES) nw = THEATER_MAX_WRITES;

    /* 页面读取前先确认涉及的补丁文件都存在，缺文件直接跳过读取 */
    for (int i = 0; i < nw; i++) {
        const char *path = theater_patch_path_for(d->w[i].file);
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
        const TheaterPatchWrite *w = &d->w[i];
        const char *path = theater_patch_path_for(w->file);
        int len = w->len;
        if (len < 1 || len > 16) len = 4;
        char one[64], rerr[160];
        if (patch_read_hex(path, w->offset, len, one, sizeof one, rerr, sizeof rerr) != 0) {
            it->ok = 0;
            snprintf(it->err, sizeof it->err, "第 %d 处%.110s", i + 1, rerr);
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

int theater_patch_read_all(TheaterPatches *tp)
{
    if (!tp) return -1;
    memset(tp, 0, sizeof *tp);
    for (int i = 0; i < THEATER_PATCH_COUNT; i++) {
        theater_patch_read_item(tp, i);
        if (tp->items[i].state == 1) tp->on_n++;
        if (tp->items[i].state != 0 && tp->items[i].state != 1) tp->unknown_n++;
    }
    return 0;
}

int theater_patch_set_item(TheaterPatches *tp, int idx, int on)
{
    if (!tp || idx < 0 || idx >= THEATER_PATCH_COUNT) return -1;
    const TheaterPatchDef *d = &THEATER_PATCH_DEFS[idx];
    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > THEATER_MAX_WRITES) nw = THEATER_MAX_WRITES;

    int fail = 0;
    char fail_msg[160] = "";
    for (int i = 0; i < nw; i++) {
        const TheaterPatchWrite *w = &d->w[i];
        unsigned char bytes[16];
        const char *code = on ? w->applied : w->orig;
        int len = w->len;
        if (len < 1 || len > 16) len = 4;
        if (patch_parse_hex(code, len, bytes, 16) != 0) {
            snprintf(fail_msg, sizeof fail_msg, "第 %d 处机器码配置格式错误：%s", i + 1, code);
            fail = 1;
            break;
        }
        const char *path = theater_patch_path_for(w->file);
        char msg[160];
        if (patch_write_block(path, w->offset, bytes, len, msg, sizeof msg) != 0) {
            snprintf(fail_msg, sizeof fail_msg, "第 %d 处%.110s", i + 1, msg);
            fail = 1;
            break;
        }
    }

    theater_patch_read_all(tp);
    TheaterPatchItem *after = &tp->items[idx];
    if (fail) {
        snprintf(after->err, sizeof after->err, "%s", fail_msg);
        return -1;
    }
    if (after->state != (on ? 1 : 0)) {
        snprintf(after->err, sizeof after->err, "写入后回读不一致（当前机器码 %.80s）",
                 after->ok ? after->code : "读取失败");
        return -1;
    }
    return 0;
}
