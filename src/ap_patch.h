/* ap_patch.h — 「辅助驾驶」补丁配置（libQtCarGUI.so.1.0.0 / libQtCarVAPI.so.1.0.0）
 *
 * 开关共用 libQtCarGUI.so.1.0.0 补丁文件（patch_path_gui()）：
 *   01 智能召唤距离 1000m（4 处）：
 *      47448929（0x2D3F3E1）Type14 +0x24：18B → 1000.0f
 *      47448961（0x2D3F401）Type14 +0x28：18B → 1000.0f
 *      47434161（0x2D3CF31）updateSmartSummonState LeashTravel 输出：21B → 1000.0
 *      47434213（0x2D3CF65）updateSmartSummonState LeashProximity 输出：21B → 1000.0
 *   02 解除界面限制（AP 仍需真实系带）（5 处）：
 *      37831460（0x24136A4）isAutoparkAvailable：DAS_autoparkReady 门控不拦截
 *      37831786（0x24137EA）isAutoUnparkAvailable：DAS_autoparkReady 门控不拦截
 *      37835904（0x2414820）statusChanged：DAS_autoparkReady 门控不拦截
 *      37910090（0x242782A）AutoparkControlsView::statusChanged：直接进入可用分支
 *      37840039（0x2414B07）AutoparkManager::startAvailableAutoparkSpace：空间为 0 也继续发 BeginParking
 *   03 自动换挡（GUI 2 处 + VAPI 2 处）：
 *      GUI 63850464（0x3CE3DC0）VehicleUtils::isSmartShiftAllowed：4883ec08 -> b001c390
 *      GUI 63850512（0x3CE3DF0）VehicleUtils::isAutoshiftDriveReverseAllowed：55534883 -> b001c390
 *      VAPI 7560416（0x735B60）VehicleUtils::isSmartShiftAllowed：4883ec08 -> b001c390
 *      VAPI 7560464（0x735B90）VehicleUtils::isAutoshiftDriveReverseAllowed：55534883 -> b001c390
 *   04 AP 速度限制（VAPI 2 处）：
 *      7897235（0x788453）GpsVehicleSpeedMessage::assembleMessage：83e07f -> 83c880
 *      7901953（0x789C41）AutopilotControlMessage::assembleMessage：83e001 -> 31c090
 */
#ifndef PATCHMANAGER_AP_PATCH_H
#define PATCHMANAGER_AP_PATCH_H

#define AP_PATCH_COUNT 4
#define AP_MAX_WRITES 5

typedef struct ApPatchWrite {
    long offset;             /* 文件内字节偏移 */
    int  len;                /* 机器码字节数 */
    const char *orig;        /* 原厂机器码（十六进制字符串） */
    const char *applied;     /* 补丁后机器码 */
    const char *file;        /* 所属补丁文件（libQtCarGUI.so.1.0.0 / libQtCarVAPI.so.1.0.0） */
} ApPatchWrite;

typedef struct ApPatchDef {
    const char *id;          /* 序号：01 / 02 */
    const char *title;       /* 界面标题 */
    const char *func;        /* 说明分组 */
    const char *detail;      /* 改动说明 */
    int write_n;             /* 该开关包含的写入点数量（1..AP_MAX_WRITES） */
    ApPatchWrite w[AP_MAX_WRITES];
} ApPatchDef;

extern const ApPatchDef AP_PATCH_DEFS[AP_PATCH_COUNT];
extern const char *const AP_PATCH_FILE_NAME;
extern const char *const AP_PATCH_FILE_VAPI;
const char *ap_patch_path_for(const char *file_name);

typedef struct ApPatchItem {
    int  state;      /* 1 = 已开启（补丁字节），0 = 已关闭（原厂字节），-1 = 未知/读取失败/部分写入 */
    int  ok;         /* 本次读取是否成功 */
    char code[256];  /* 实际读到的机器码（多处用 " / " 连接） */
    char err[256];   /* 失败原因 */
} ApPatchItem;

typedef struct ApPatches {
    ApPatchItem items[AP_PATCH_COUNT];
    int on_n;        /* 已开启数量 */
    int unknown_n;   /* 未知/读取失败数量 */
} ApPatches;

int ap_patch_read_all(ApPatches *fp);
int ap_patch_read_item(ApPatches *fp, int idx);
int ap_patch_set_item(ApPatches *fp, int idx, int on);
const char *ap_patch_path(void);

#endif
