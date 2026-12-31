/* personal_patch.h — 「个性功能」页补丁配置（libQtCarGUI.so.1.0.0）
 *
 * 6 个开关共用 libQtCarGUI.so.1.0.0 补丁文件（patch_path_gui()）：
 *   01 副驾驶出风口关闭（VehicleUtils::supportsVentShutoff）@ 59474672：
 *      e96b31adfd -> b001c39090
 *   02 车辆欢迎动画（VehicleUtils::supportsVehicleIntro）@ 59477280：
 *      41545553 -> b001c390
 *   03 前雾灯开关许可（VehicleUtils::frontFogLightsAllowed）@ 59398368（0x38A43E0）：
 *      41564155 -> b001c390
 *   04 前雾灯按钮显示（FogLightsContainer 构造跳过 VAPI_hasFrontFog 检查）@ 36183544（0x2281AD8）：
 *      0f84a2010000 -> 909090909090
 *   05 前雾灯车型检测（VehicleUtils::hasFrontFogLights）@ 59397952（0x38A4240）：
 *      55534883 -> b001c390
 *   06 个性喇叭（8 处，合并原 8 项补丁）：
 *      updateButtonStates 驻车判定 #1~#4、externalSpeakerStateChanged 驻车判定、
 *      自定义行人警示音许可、换档回调跳过行驶档停声（2B）、换档回调 isCarParked
 */
#ifndef PATCHMANAGER_PERSONAL_PATCH_H
#define PATCHMANAGER_PERSONAL_PATCH_H

#include <stddef.h>

#define PERSONAL_PATCH_COUNT 6
#define PERSONAL_MAX_WRITES 8

typedef struct PersonalPatchWrite {
    long offset;             /* 文件内字节偏移 */
    int  len;                /* 机器码字节数 */
    const char *orig;        /* 原厂机器码（十六进制字符串） */
    const char *applied;     /* 补丁后机器码 */
} PersonalPatchWrite;

typedef struct PersonalPatchDef {
    const char *id;          /* 序号：01 ~ 06 */
    const char *title;       /* 界面标题 */
    const char *func;        /* 目标函数 */
    const char *detail;      /* 改动说明 */
    int write_n;             /* 该开关包含的写入点数量（1..PERSONAL_MAX_WRITES） */
    PersonalPatchWrite w[PERSONAL_MAX_WRITES];
} PersonalPatchDef;

extern const PersonalPatchDef PERSONAL_PATCH_DEFS[PERSONAL_PATCH_COUNT];

typedef struct PersonalPatchItem {
    int  state;      /* 1 = 已开启（补丁字节），0 = 已关闭（原厂字节），-1 = 未知/读取失败/部分写入 */
    int  ok;         /* 本次读取是否成功 */
    char code[256];  /* 实际读到的机器码（多处用 " / " 连接） */
    char err[256];   /* 失败原因 */
} PersonalPatchItem;

typedef struct PersonalPatches {
    PersonalPatchItem items[PERSONAL_PATCH_COUNT];
    int on_n;        /* 已开启数量 */
    int unknown_n;   /* 未知/读取失败数量 */
} PersonalPatches;

int  personal_patch_read_all(PersonalPatches *wp);
int  personal_patch_read_item(PersonalPatches *wp, int idx);
int  personal_patch_set_item(PersonalPatches *wp, int idx, int on);

#endif