/* tls_patch.h — 「红绿灯和停车标志」P07 补丁配置（GUI 4 项 + VAPI 5 项）
 *
 * GUI = libQtCarGUI.so.1.0.0（patch_path_gui()）：
 *   01 TLSSC::hasFSDStopsControl（GUI）@ 59414704：55534883ec28 -> b001c3909090
 *   02 TLSSC::isFSDStopsControlAllowed（GUI）@ 59494352：4883ec08 -> b001c390
 *   03 TLSSC::isStopsLocationApproved（GUI）@ 59494288：4883ec08 -> b001c390
 *   04 TLSSC::hasFSDStopsMaps（GUI）@ 59415216：55534883ec28 -> b001c3909090
 * VAPI = libQtCarVAPI.so.1.0.0（PATCHMANAGER_VAPI_PATCH_FILE 或 patch 目录）：
 *   05 TLSSC::isStopsApprovedCountryCode（VAPI）@ 6441088：415455534883ec20 -> b001c39090909090
 *   06 TLSSC::hasFSDStopsControl（VAPI）@ 6441264：55534883ec28 -> b001c3909090
 *   07 TLSSC::hasFSDStopsMaps（VAPI）@ 6441776：55534883ec28 -> b001c3909090
 *   08 TLSSC::isStopsLocationApproved（VAPI）@ 6520848：4883ec08 -> b001c390
 *   09 TLSSC::isFSDStopsControlAllowed（VAPI）@ 6520912：4883ec08 -> b001c390
 */
#ifndef PATCHMANAGER_TLS_PATCH_H
#define PATCHMANAGER_TLS_PATCH_H

#define TLS_PATCH_COUNT 9

typedef struct TlsPatchDef {
    const char *id;          /* 序号：01 ~ 09（按界面行顺序） */
    const char *title;       /* 界面标题 */
    const char *func;        /* 说明分组 */
    const char *detail;      /* 改动说明 */
    long offset;             /* 文件内字节偏移 */
    int  len;                /* 机器码字节数 */
    const char *orig;        /* 原厂机器码（十六进制字符串） */
    const char *applied;     /* 补丁后机器码 */
    const char *file;        /* 所属补丁文件（libQtCarGUI.so.1.0.0 / libQtCarVAPI.so.1.0.0） */
} TlsPatchDef;

extern const TlsPatchDef TLS_PATCH_DEFS[TLS_PATCH_COUNT];
extern const char *const TLS_PATCH_FILE_GUI;
extern const char *const TLS_PATCH_FILE_VAPI;
const char *tls_patch_path_for(const char *file_name);
const char *tls_patch_path(void);

typedef struct TlsPatchItem {
    int  state;      /* 1 = 已开启（补丁字节），0 = 已关闭（原厂字节），-1 = 未知/读取失败 */
    int  ok;         /* 本次读取是否成功 */
    char code[40];   /* 实际读到的机器码（十六进制） */
    char err[160];   /* 失败原因 */
} TlsPatchItem;

typedef struct TlsPatches {
    TlsPatchItem items[TLS_PATCH_COUNT];
    int on_n;        /* 已开启数量 */
    int unknown_n;   /* 未知/读取失败数量 */
} TlsPatches;

int tls_patch_read_all(TlsPatches *tp);
int tls_patch_read_item(TlsPatches *tp, int idx);
int tls_patch_set_item(TlsPatches *tp, int idx, int on);

#endif
