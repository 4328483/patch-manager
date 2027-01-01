/* app.h — patch管理器 共享数据结构与界面接口 */
#ifndef PATCHMANAGER_APP_H
#define PATCHMANAGER_APP_H

#include <stdint.h>
#include "personal_patch.h"
#include "ota_patch.h"
#include "theater_patch.h"
#include "ap_patch.h"
#include "fsd_ctrl_patch.h"
#include "drive_patch.h"
#include "tls_patch.h"
#include "sys_patch.h"
#include "patch_mount.h"

#define PM_VERSION "0.1.66"
#define PM_PAGE_COUNT 10
#define PM_PAGE_FILES_MAX 4
#define PM_FIRMWARE_DEFAULT "2026.26.300.12"

/* 可点击区域 id */
enum {
    HOT_NAV_BASE = 100,      /* 100..109：侧栏十个页面（0 首页 + 8 个功能页 + 关于） */
    HOT_COLLAPSE = 110,
    HOT_REFRESH  = 120,
    HOT_RESTART  = 121,
    HOT_RESTART_VEHICLE = 122,
    HOT_RESTART_CARSERVER = 123,
    HOT_RESTART_CHEYU = 124,   /* 重启车鱼服务：切回 tesla.vohico 并 sv up + sv restart */
    HOT_ENTER_SERVICE_MODE = 125, /* 进入维护模式：写入 GUI_serviceMode 并重启 QtCar */
    HOT_UPDATE_CHECK = 126,       /* 关于页：检查在线更新 */
    HOT_UPDATE_APPLY = 127,       /* 关于页：下载并安装在线更新 */
    HOT_UNINSTALL = 128,          /* 关于页：展开卸载确认 */
    HOT_UNINSTALL_CONFIRM = 129,  /* 关于页：确认卸载 */
    HOT_UNINSTALL_CANCEL = 130,   /* 关于页：取消卸载 */
    HOT_PERSONAL_SWITCH_BASE = 1000, /* 1000+序号：个性功能各补丁开关（整行可点） */
    HOT_OTA_SWITCH_BASE = 1100,  /* 1100+序号：OTA屏蔽与弹窗各补丁开关（整行可点） */
    HOT_THEATER_SWITCH_BASE = 1300, /* 1300+序号：行车播放各补丁开关（整行可点） */
    HOT_AP_SWITCH = 1400,        /* 辅助驾驶：补丁开关（整行可点） */
    HOT_DRIVE_SWITCH_BASE = 1500, /* 1500+序号：驾驶动态各补丁开关（整行可点） */
    HOT_TLS_SWITCH_BASE = 1600,   /* 1600+序号：红绿灯和停车标志各补丁开关（整行可点） */
    HOT_SYS_SWITCH_BASE = 1700,   /* 1700+序号：系统功能各补丁开关（整行可点） */
    HOT_FSD_CTRL_SWITCH_BASE = 1800, /* 1800+序号：FSD控制权 12 个补丁开关（整行可点） */
    HOT_PAGE_BASE = 1000,    /* 1000+：各功能页自定义控件（在 pages_action 中处理） */
    HOT_HOME_ACTION_BASE = 2000, /* 2000+行号：首页每行「挂载 / 覆盖挂载 / 卸载(本目录)」按钮 */
    HOT_HOME_UNMOUNT_BASE = 3000, /* 3000+行号：首页每行「卸载(其它来源)」按钮 */
    HOT_HOME_COPY = 4000,        /* 首页「一键复制到patch目录」按钮 */
    HOT_HOME_MOUNT_ALL = 4001,   /* 首页挂载卡片右上角「挂载全部 / 卸载全部」按钮 */
    HOT_HOME_DELETE_BASE = 5000  /* 5000+行号：首页每行「删除挂载文件」按钮 */
};

typedef struct Hot { int id; float x, y, w, h; } Hot;

typedef struct App {
    int w, h;
    int page;                /* 0 首页，1 个性功能（含个性喇叭总开关），2 行车播放，3 辅助驾驶，4 FSD控制权，5 驾驶动态，6 红绿灯和停车标志，7 OTA屏蔽与弹窗，8 系统功能，9 关于 */
    int collapsed;           /* 侧栏收起 */
    float scroll, max_scroll, content_h;
    int hover_id, pressed_id;
    int mouse_down, dragging_moved;
    float press_x, press_y, drag_start_scroll;
    int has_mouse, last_mx, last_my;
    double now;              /* 单调时钟（秒） */
    int refreshing;
    double refresh_until;
    char toast[160];
    int toast_kind;          /* 0 无，1 ok，2 warn，3 error */
    double toast_until;
    int restart_pending;     /* 0 无，1 qtcar-vehicle，2 qtcar-carserver（轮询确认结果） */
    int restart_old_pid;
    double restart_deadline;
    double restart_next_poll;
    char home_dir[512];
    char firmware[64];
    int update_busy;
    double update_next_poll;
    char update_phase[24];
    char update_latest[32];
    char update_notes[192];
    char update_msg[192];
    int uninstall_confirm;   /* 关于页：显示卸载确认 */
    int uninstall_busy;      /* 关于页：已启动卸载脚本 */
    int paused;
    int dirty;               /* 请求重绘 */
    int hot_n;
    Hot hots[96];
    PersonalPatches personal;    /* 个性功能：4 个补丁开关状态（含个性喇叭） */
    OtaPatches ota;          /* OTA屏蔽与弹窗：4 个补丁开关状态 */
    TheaterPatches theater;  /* 行车播放：3 个补丁开关状态（01 剧场/视频/游戏 + 02 车鱼 + 03 行驶中允许游戏） */
    ApPatches ap;          /* 辅助驾驶：4 个补丁开关状态（智能召唤距离 + 自动泊车界面限制 + 自动换挡 + AP 速度限制） */
    FsdCtrlPatches fsd_ctrl; /* FSD控制权：12 个补丁开关状态（每个函数 GUI + VAPI 各 1 处） */
    DrivePatches drive;      /* 驾驶动态：2 个补丁开关状态（P06 + P10） */
    TlsPatches tls;          /* 红绿灯和停车标志：9 个补丁开关状态（P07：GUI 4 + VAPI 5） */
    SysPatches sys;          /* 系统功能：3 个补丁开关状态（配置变化不自动重启 + 远程摄像头访问 + 喷漆车间自定义车膜） */
    PatchMounts mounts;      /* 首页：patch 目录下各补丁文件挂载状态 */
    int page_file_status[PM_PAGE_COUNT][PM_PAGE_FILES_MAX]; /* 各功能页补丁文件状态：不存在/未挂载/已挂载 */
} App;

void   app_init(App *a, const char *home, const char *firmware);
void   app_load_prefs(App *a);
void   app_save_prefs(App *a);

void   ui_draw(App *a);
int    ui_hit(App *a, float x, float y);
void   ui_activate(App *a, int id);
void   ui_pointer_down(App *a, float x, float y);
void   ui_pointer_move(App *a, float x, float y);
void   ui_pointer_up(App *a, float x, float y);
void   ui_scroll(App *a, float dy);
void   ui_tick(App *a);
double ui_next_timer(App *a);
int    ui_animating(App *a);

/* 各功能页的自定义交互入口（后续加开关/滑杆/按钮时在这里扩展） */
void   pages_action(App *a, int id);

#endif