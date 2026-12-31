/* theater_patch.h — 「行车播放」补丁配置（libQtCarGUI.so.1.0.0 + ChromiumWebAppAdapter）
 *
 * 3 个开关：
 *   01  剧场/视频/游戏 放行许可：合并 12 处 GUI 补丁（剧场放行链 10 处 + updateVideoEnabled 2 处）
 *   02  车鱼视听放行：ChromiumWebAppAdapter 挡位闸门（独立补丁文件）
 *   03  行驶中允许游戏：4 处 GUI 补丁（游戏行驶状态 + 游戏窗口 + 前屏入口 + 乘客占用暂停）
 */
#ifndef PATCHMANAGER_THEATER_PATCH_H
#define PATCHMANAGER_THEATER_PATCH_H

#define THEATER_PATCH_COUNT 3
#define THEATER_MAX_WRITES 12

typedef struct TheaterPatchWrite {
    long offset;             /* 文件内字节偏移 */
    int  len;                /* 机器码字节数 */
    const char *orig;        /* 原厂机器码（十六进制字符串） */
    const char *applied;     /* 补丁后机器码 */
    const char *file;        /* 所属补丁文件（libQtCarGUI.so.1.0.0 / ChromiumWebAppAdapter） */
} TheaterPatchWrite;

typedef struct TheaterPatchDef {
    const char *id;          /* 序号：01 ~ 03（按界面行顺序） */
    const char *title;       /* 界面标题 */
    const char *func;        /* 说明分组 */
    const char *detail;      /* 改动说明 */
    int write_n;             /* 该开关包含的写入点数量（1..THEATER_MAX_WRITES） */
    TheaterPatchWrite w[THEATER_MAX_WRITES];
} TheaterPatchDef;

extern const TheaterPatchDef THEATER_PATCH_DEFS[THEATER_PATCH_COUNT];
extern const char *const THEATER_PATCH_FILE_NAME;
extern const char *const THEATER_PATCH_FILE_CHROMIUM;
const char *theater_patch_path_for(const char *file_name);

typedef struct TheaterPatchItem {
    int  state;      /* 1 = 已开启（全部补丁字节），0 = 已关闭（全部原厂字节），-1 = 未知/不一致/读取失败 */
    int  ok;         /* 本次读取是否成功 */
    char code[256];  /* 实际读到的机器码（多处用 " / " 连接） */
    char err[160];   /* 失败原因 */
} TheaterPatchItem;

typedef struct TheaterPatches {
    TheaterPatchItem items[THEATER_PATCH_COUNT];
    int on_n;        /* 已开启数量 */
    int unknown_n;   /* 未知/读取失败数量 */
} TheaterPatches;

int theater_patch_read_all(TheaterPatches *tp);
int theater_patch_read_item(TheaterPatches *tp, int idx);
int theater_patch_set_item(TheaterPatches *tp, int idx, int on);
const char *theater_patch_path(void);

#endif
