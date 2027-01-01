/* ui.c — 主题、矢量图标、页面布局与绘制、交互状态 */
#include "app.h"
#include "gl2d.h"
#include "text.h"
#include "personal_patch.h"
#include "common/patch_path.h"
#include "ota_patch.h"
#include "theater_patch.h"
#include "ap_patch.h"
#include "drive_patch.h"
#include "tls_patch.h"
#include "sys_patch.h"

#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ------------------------------------------------------------------ 配色（对应参考界面） */
#define C_BG_SIDE      0x111111FFu
#define C_BG_MAIN      0x191A1CFFu
#define C_CARD         0x1E2023FFu
#define C_CARD_LINE    0x292B2FFFu
#define C_RULE         0x26282CFFu
#define C_FOOT_LINE    0x202225FFu

#define C_TITLE        0xF2F2F3FFu
#define C_TEXT         0xEFEFEFFFu
#define C_LEAD         0x9A9DA2FFu
#define C_SECTION      0x8F9297FFu
#define C_BODY         0xC8CACDFFu
#define C_KV_LABEL     0x7C7F84FFu
#define C_FOOT         0x66696EFFu
#define C_MUTED        0x8C8F94FFu
#define C_DIM          0x6E7175FFu

#define C_ACCENT       0x3E6AE1FFu
#define C_NAV          0x97999EFFu
#define C_NAV_ICON     0x8B8E93FFu
#define C_NAV_HOVER_BG 0x191A1DFFu
#define C_NAV_HOVER_FG 0xDADBDDFFu
#define C_ACTIVE_BG    0x242528FFu
#define C_WHITE        0xFFFFFFFFu

#define C_ACTION_BG    0x232529FFu
#define C_ACTION_LINE  0x303338FFu
#define C_ACTION_FG    0xD9DADDFFu
#define C_ACTION_HOVER_BG   0x2B2E33FFu
#define C_ACTION_HOVER_LINE 0x3A3D43FFu
#define C_ACTION_PRESS_BG   0x1B1D21FFu
#define C_ACTION_PRESS_LINE 0x4A4D55FFu
#define C_ACCENT_HOVER      0x4E78EEFFu
#define C_ACCENT_PRESS      0x2B4DB8FFu

#define C_EMPTY_BG     0x1D1F22FFu
#define C_EMPTY_LINE   0x2F3237FFu
#define C_EMPTY_ICON_BG 0x24272CFFu
#define C_EMPTY_ICON_LINE 0x2E3238FFu
#define C_EMPTY_ICON_FG 0x7FA0F4FFu
#define C_EMPTY_TITLE  0xE9EAECFFu
#define C_EMPTY_DESC   0x85888DFFu
#define C_META_BG      0x222529FFu
#define C_META_LINE    0x2D3035FFu
#define C_META_FG      0x9B9EA4FFu

#define C_FOOT_BAR_LINE 0x1E1F22FFu
#define C_CONN_FG      0x9B9EA3FFu
#define C_OK           0x2FB67CFFu
#define C_WARN         0xE8A33DFFu
#define C_ERR          0xE5534BFFu
#define C_TOAST_BG     0x22262CFFu
#define C_TOAST_LINE   0x33363CFFu
#define C_TOAST_FG     0xE8E9EBFFu
#define C_COLLAPSE_HOVER_BG 0x1D1E21FFu

/* ------------------------------------------------------------------ 页面数据 */
enum { IC_HOME = 0, IC_SPARKLES, IC_MEGAPHONE, IC_FILM, IC_FSD, IC_KEY, IC_DRIVE, IC_TRAFFIC, IC_CHEYU, IC_OTA, IC_SYSTEM, IC_ABOUT };

typedef struct {
    const char *title;
    const char *lead;
    int icon;
    const char *empty_title;
    const char *empty_desc;
    const char *empty_meta;
    const char *kv_labels[6];
    const char *kv_values[6];
    int kv_n;
} PageDef;

static const PageDef PAGES[PM_PAGE_COUNT] = {
    {
        "首页",
        "查看 patch 目录下各补丁文件的挂载状态：已挂载表示已通过 bind 挂载覆盖系统路径。\n"
        "挂载后需重启 QtCar 才会加载新库，车机重启后需重新挂载。",
        IC_HOME,
        "「首页」暂无数据",
        "页面框架已就绪。",
        "模块 · 首页",
        { "补丁目录", "系统目录", "挂载方式", "适用固件", NULL, NULL },
        { PATCH_DIR_DEFAULT,
          PATCH_TARGET_DIR_DEFAULT,
          "mount --bind <补丁文件> <目标文件>",
          "Tesla 2026.26.300.12 · MCU（AMD）", NULL, NULL },
        4
    },
    {
        "个性功能",
        "管理「个性功能」补丁：副驾驶出风口关闭、车辆欢迎动画、前雾灯 3 个独立开关（许可 / 按钮显示 / 车型检测），以及个性喇叭总开关（合并 8 处补丁）。\n"
        "打开下方开关会把补丁后机器码写入补丁文件，关闭则写回原厂机器码；改动后重启 QtCar 即可生效。",
        IC_SPARKLES,
        "「个性功能」控制项待接入",
        "页面框架已就绪。后续加入的开关、参数与实时回读状态会显示在这个区域。",
        "模块 · 个性功能",
        { "补丁作用", "关键函数", "涉及文件", "适用固件", NULL, NULL },
        { "欢迎动画可正常播放；空调界面出现副驾出风口关闭开关；前雾灯许可、按钮显示、车型检测分别独立控制；个性喇叭去掉挡位与通话外放限制。",
          "VehicleUtils::supportsVehicleIntro · supportsVentShutoff · frontFogLightsAllowed · FogLightsContainer · hasFrontFogLights · 个性喇叭 8 处机器码",
          "libQtCarGUI.so.1.0.0",
          "Tesla 2026.26.300.12 · MCU（AMD）", NULL, NULL },
        4
    },
    {
        "行车播放",
        "管理「行车播放」补丁：剧场应用在任意挡位都可点开、可播视频，挡内（D / R / N）允许进入全屏并显示全屏按钮；\n"
        "D 挡打开车鱼视听，点击内容可直接出画面；第 03 项独立放行行驶中游戏（游戏状态、游戏窗口、前屏入口与乘客占用限制）。每个开关独立写入或恢复原厂机器码，重启 QtCar 生效。",
        IC_FILM,
        "「行车播放」控制项待接入",
        "页面框架已就绪。后续加入的开关、参数与实时回读状态会显示在这个区域。",
        "模块 · 行车播放",
        { "补丁作用", "关键函数", "保留限制", "涉及文件", "适用固件", NULL },
        { "剧场应用可点、全挡位可播视频与游戏；挡内允许进入全屏；D 挡车鱼视听可正常出画面；行驶中可打开前屏 Arcade 游玩。",
          "TheaterManager::theaterAllowed · VideoManager::allowVideoPlaybackInAllGears · "
          "GamesManager::gameIsEnabledInDriveShiftState · EmbeddedGameWindow::allowInDrive · "
          "ChromiumWebAppAdapter::更新播放挡位闸门",
          "双闪、通话、语音、紧急呼叫、供电恢复等其余限制保持原样。",
          "libQtCarGUI.so.1.0.0",
          "Tesla 2026.26.300.12 · MCU（AMD）", NULL },
        5
    },
    {
        "辅助驾驶",
        "管理「辅助驾驶」补丁：延长智能召唤距离、解除自动泊车界面限制，并解锁自动换挡与 AP 速度限制。\n"
        "每个开关独立写入或恢复原厂机器码；含 VAPI 的开关需同时重启 QtCar 与 qtcar-vehicle。",
        IC_FSD,
        "「辅助驾驶」控制项待接入",
        "页面框架已就绪。后续加入的开关、参数与实时回读状态会显示在这个区域。",
        "模块 · 辅助驾驶",
        { "补丁作用", "关键函数", "涉及文件", "适用固件", NULL, NULL },
        { "延长智能召唤距离；解除自动泊车界面限制（AP 仍需真实系带）；自动换挡可用；放宽 AP 速度限制。",
          "VehicleUtils::isSmartShiftAllowed · isAutoshiftDriveReverseAllowed · 智能召唤 · AutopilotControlMessage",
          "libQtCarGUI.so.1.0.0 · libQtCarVAPI.so.1.0.0",
          "Tesla 2026.26.300.12 · MCU（AMD）", NULL, NULL },
        4
    },
    {
        "FSD控制权",
        "管理「FSD控制权」补丁：解锁FSD相关功能，需要购买64000,没买的不建议开启\n"
        "改动后需重启 QtCar 与 qtcar-vehicle 生效。",
        IC_KEY,
        "「FSD控制权」控制项待接入",
        "页面框架已就绪。后续加入的开关、参数与实时回读状态会显示在这个区域。",
        "模块 · FSD控制权",
        { "补丁作用", "关键函数", "涉及文件", "适用固件", NULL, NULL },
        { "FSD 入口、批准区域、FSD App、控制权、自动启用、驻车启动、面板启动、目的地行为与 DAS 全自动驾驶判断全部恒为 true。",
          "VehicleUtils 9 个函数 · DasUtils 3 个函数（hasFSDControl / isCarLocalizedToFsdApprovedRegion / hasFsdApp / allowFSDControl / allowAutoEnableFsd / hasStartFsdFromPark / startFsdFromFsdPanelEnabled / enableStartFsdFromParkPreference / hasFsdDestinationBehavior / startFsdFromParkEnabled / hasFullSelfDriving / fullSelfDrivingEnabled）",
          "libQtCarGUI.so.1.0.0 · libQtCarVAPI.so.1.0.0",
          "Tesla 2026.26.300.12 · MCU（AMD）", NULL, NULL },
        4
    },
    {
        "驾驶动态",
        "管理「驾驶动态」补丁：开放牵引力控制滑块，并解锁加速模式完整三档（含性能档）。\n"
        "每个开关独立写入或恢复原厂机器码；改动后重启 QtCar 即可生效。",
        IC_DRIVE,
        "「驾驶动态」控制项待接入",
        "页面框架已就绪。后续加入的开关、参数与实时回读状态会显示在这个区域。",
        "模块 · 驾驶动态",
        { "补丁作用", "关键函数", "涉及文件", "适用固件", NULL, NULL },
        { "驾驶 / 动态设置出现牵引力控制滑块；加速模式出现完整三档并可切换。",
          "VehicleUtils::hasTractionControlSlider · switchLabels",
          "libQtCarGUI.so.1.0.0",
          "Tesla 2026.26.300.12 · MCU（AMD）", NULL, NULL },
        4
    },
    {
        "红绿灯和停车标志",
        "管理「红绿灯和停车标志」 设置里出现「交通灯和停车标志控制」开关，打开不再提示地区不支持，行驶时仪表显示识别出的红绿灯与停车标志。\n"
        "GUI 侧决定开关是否出现，VAPI 侧决定车辆是否真正执行；改动后重启 QtCar 和 重启 QtCar-vehicle 生效。",
        IC_TRAFFIC,
        "「红绿灯和停车标志」控制项待接入",
        "页面框架已就绪。后续加入的开关、参数与实时回读状态会显示在这个区域。",
        "模块 · 红绿灯和停车标志",
        { "补丁作用", "关键函数", "涉及文件", "适用固件", NULL, NULL },
        { "出现「交通灯和停车标志控制」开关且不再提示地区不支持；行驶时仪表显示识别结果。",
          "TLSSC::hasFSDStopsControl · isFSDStopsControlAllowed · isStopsLocationApproved · "
          "hasFSDStopsMaps · isStopsApprovedCountryCode",
          "libQtCarGUI.so.1.0.0（4 项）· libQtCarVAPI.so.1.0.0（5 项）",
          "Tesla 2026.26.300.12 · MCU（AMD）", NULL, NULL },
        4
    },
    {
        "OTA屏蔽与弹窗",
        "屏蔽车机软件 OTA 检查、更新弹窗与状态栏更新图标（libQtCarGUI.so.1.0.0）。\n"
        "改动后重启 QtCar 即可生效。",
        IC_OTA,
        "「OTA屏蔽与弹窗」控制项待接入",
        "页面框架已就绪。后续加入的开关、参数与实时回读状态会显示在这个区域。",
        "模块 · OTA屏蔽与弹窗",
        { "补丁作用", "涉及函数", "涉及文件", "适用固件", "生效方式", NULL },
        { "关闭 OTA 门控 canUpdate（返回 0），并屏蔽更新弹窗、状态栏更新项与 SoftwareUpdateManager 状态刷新。",
          "SoftwareInstallPopup::canUpdate · ScheduleStatusBarItem::updateAvailableChanged · "
          "SoftwareUpdateStatusItem::updateIcon · SoftwareUpdateManager::gearChanged",
          "libQtCarGUI.so.1.0.0",
          "Tesla 2026.26.300.12 · MCU（AMD）",
          "写入补丁文件后重启 QtCar 生效。", NULL },
        5
    },
    {
        "系统功能",
        "管理系统级补丁：配置变化不自动重启 GUI；开放远程摄像头访问；恢复喷漆车间自定义车膜（wraps / U 盘 Wraps）。\n"
        "改动后重启 QtCar 生效，远程摄像头访问还需重启 QtCarServer（qtcar-carserver）。",
        IC_SYSTEM,
        "「系统功能」控制项待接入",
        "页面框架已就绪。后续加入的开关、参数与实时回读状态会显示在这个区域。",
        "模块 · 系统功能",
        { "补丁作用", "关键函数", "涉及文件", "适用固件", NULL, NULL },
        { "配置变化后抑制 GUI 重启；解除 CN 地区排除并放行摄像头能力判断，手机端实时摄像头可用；解除喷漆车间中国区拦截，恢复内部 wraps 与 U 盘 Wraps 自定义车膜按钮加载。",
          "CarConfigChangeProcessRestarter::restartProcess · VehicleUtils 摄像头相关判断 · "
          "ColorizerEditingView（updateCopiedSkinBtns / onCachedFileChanged / onUsbAssetLoaded）",
          "libQtCarUtils.so.1.0.0 · libQtCarGUI.so.1.0.0 · libQtCarVAPI.so.1.0.0 · QtCarServer",
          "Tesla 2026.26.300.12 · MCU（AMD）", NULL, NULL },
        4
    },
    {
        "关于",
        "了解 Patch管理器 的版本信息、设计理念与功能概览。\n原生、安全、可控——为特斯拉车机打造的本地补丁管理工具。\n"
        "不修改任何系统文件，重启即可还原原厂系统。\n",
        IC_ABOUT,
        "「关于」信息待接入",
        "页面框架已就绪。",
        "模块 · 关于",
        { "软件名称", "当前版本", "作者", "适用固件", NULL, NULL },
        { "Patch管理器", PM_VERSION, "悦哥",
          "Tesla 2026.26.300.12 · MCU（AMD）", NULL, NULL },
        4
    }
};

/* ------------------------------------------------------------------ 基础工具 */
static int pt_in(float px, float py, float x, float y, float w, float h)
{
    return px >= x && py >= y && px < x + w && py < y + h;
}

static float side_width(const App *a)
{
    if (a->collapsed) return 78.0f;
    return a->w >= 1500 ? 296.0f : 268.0f;
}

static void add_hot(App *a, int id, float x, float y, float w, float h)
{
    if (a->hot_n < (int)(sizeof a->hots / sizeof a->hots[0]) && w > 0 && h > 0)
        a->hots[a->hot_n++] = (Hot){ id, x, y, w, h };
}

/* 基线：让 px 的字形在 [top, top+box_h] 的行盒里垂直居中 */
static float baseline_in(float top, float box_h, float px)
{
    return top + box_h * 0.5f + px * 0.36f;
}

/* ------------------------------------------------------------------ 矢量图标 */
static void star4(float cx, float cy, float r, uint32_t col)
{
    float in = r * 0.30f;
    float px[8], py[8];
    for (int i = 0; i < 8; i++) {
        float ang = (-90.0f + i * 45.0f) * (float)M_PI / 180.0f;
        float rr = (i & 1) ? in : r;
        px[i] = cx + cosf(ang) * rr;
        py[i] = cy + sinf(ang) * rr;
    }
    for (int i = 0; i < 8; i++) {
        int j = (i + 1) & 7;
        g2_tri(cx, cy, px[i], py[i], px[j], py[j], col);
    }
}

static void icon_sparkles(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
    star4(cx - 1.0f * k, cy - 1.5f * k, 7.6f * k, col);
    star4(cx + 6.6f * k, cy + 5.4f * k, 3.2f * k, col);
}

static void icon_megaphone(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
#define GX(v) (cx + ((v) - 12.0f) * k)
#define GY(v) (cy + ((v) - 12.0f) * k)
    /* 喇叭锥体 */
    g2_tri(GX(3.2f), GY(10.4f), GX(9.8f), GY(5.6f), GX(9.8f), GY(18.4f), col);
    g2_tri(GX(3.2f), GY(10.4f), GX(9.8f), GY(18.4f), GX(3.2f), GY(13.6f), col);
    /* 手柄 */
    g2_line_cap(GX(7.2f), GY(15.2f), GX(7.2f), GY(18.6f), 2.0f * k, col);
    /* 声波弧线 */
    float w = 1.9f * k;
    float c2x = GX(15.6f), c2y = GY(12.0f), r = 5.0f * k;
    float prevx = 0, prevy = 0;
    for (int i = 0; i <= 10; i++) {
        float ang = (-42.0f + i * 8.4f) * (float)M_PI / 180.0f;
        float x = c2x + cosf(ang) * r, y = c2y + sinf(ang) * r;
        if (i > 0) g2_line(prevx, prevy, x, y, w, col);
        prevx = x; prevy = y;
    }
    g2_circle(c2x + cosf(-42.0f * (float)M_PI / 180.0f) * r, c2y + sinf(-42.0f * (float)M_PI / 180.0f) * r, w * 0.5f, col);
    g2_circle(prevx, prevy, w * 0.5f, col);
#undef GX
#undef GY
}

static void icon_film(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
#define GX(v) (cx + ((v) - 12.0f) * k)
#define GY(v) (cy + ((v) - 12.0f) * k)
    float t = 1.8f * k;
    g2_rrect_line(GX(3), GY(4.5f), 18.0f * k, 15.0f * k, 2.6f * k, t, col);
    g2_line(GX(7.5f), GY(5.2f), GX(7.5f), GY(18.8f), t, col);
    g2_line(GX(16.5f), GY(5.2f), GX(16.5f), GY(18.8f), t, col);
    g2_line(GX(3.8f), GY(9.5f), GX(7.5f), GY(9.5f), t, col);
    g2_line(GX(3.8f), GY(14.5f), GX(7.5f), GY(14.5f), t, col);
    g2_line(GX(16.5f), GY(9.5f), GX(20.2f), GY(9.5f), t, col);
    g2_line(GX(16.5f), GY(14.5f), GX(20.2f), GY(14.5f), t, col);
#undef GX
#undef GY
}

static void icon_cheyu(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
#define GX(v) (cx + ((v) - 12.0f) * k)
#define GY(v) (cy + ((v) - 12.0f) * k)
    float t = 1.8f * k;
    g2_rrect_line(GX(3), GY(4), 18.0f * k, 13.0f * k, 2.2f * k, t, col);
    g2_line_cap(GX(12), GY(17), GX(12), GY(21), t, col);
    g2_line_cap(GX(8), GY(21), GX(16), GY(21), t, col);
    g2_tri(GX(10.2f), GY(8.0f), GX(14.8f), GY(10.5f), GX(10.2f), GY(13.0f), col);
#undef GX
#undef GY
}

static void icon_fsd(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
#define GX(v) (cx + ((v) - 12.0f) * k)
#define GY(v) (cy + ((v) - 12.0f) * k)
    float t = 1.8f * k;
    /* 方向盘造型 */
    g2_ring(cx, cy, 8.4f * k, t, col);
    g2_circle(cx, cy, 2.1f * k, col);
    g2_line_cap(GX(5.2f), GY(11.0f), GX(18.8f), GY(11.0f), t * 0.9f, col);
    g2_line_cap(GX(12.0f), GY(13.8f), GX(12.0f), GY(20.4f), t * 0.9f, col);
#undef GX
#undef GY
}

static void icon_key(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
#define GX(v) (cx + ((v) - 12.0f) * k)
#define GY(v) (cy + ((v) - 12.0f) * k)
    float t = 1.9f * k;
    /* 钥匙：权限 / 控制权 */
    g2_ring(GX(7.6f), GY(10.6f), 4.4f * k, t, col);
    g2_circle(GX(7.6f), GY(10.6f), 1.3f * k, col);
    g2_line_cap(GX(11.5f), GY(13.0f), GX(20.0f), GY(19.4f), t, col);
    g2_line_cap(GX(16.6f), GY(16.9f), GX(15.2f), GY(18.5f), t, col);
    g2_line_cap(GX(18.7f), GY(18.5f), GX(17.3f), GY(20.1f), t, col);
#undef GX
#undef GY
}

static void icon_drive(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
#define GX(v) (cx + ((v) - 12.0f) * k)
#define GY(v) (cy + ((v) - 12.0f) * k)
    float t = 1.8f * k;
    /* 三条滑杆：驾驶动态调节 */
    g2_line_cap(GX(4.5f), GY(7.0f), GX(19.5f), GY(7.0f), t, col);
    g2_circle(GX(9.0f), GY(7.0f), 2.2f * k, col);
    g2_line_cap(GX(4.5f), GY(12.2f), GX(19.5f), GY(12.2f), t, col);
    g2_circle(GX(15.2f), GY(12.2f), 2.2f * k, col);
    g2_line_cap(GX(4.5f), GY(17.4f), GX(19.5f), GY(17.4f), t, col);
    g2_circle(GX(10.8f), GY(17.4f), 2.2f * k, col);
#undef GX
#undef GY
}

static void icon_traffic(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
#define GX(v) (cx + ((v) - 12.0f) * k)
#define GY(v) (cy + ((v) - 12.0f) * k)
    float t = 1.8f * k;
    /* 红绿灯：灯箱 + 三色灯 + 立杆 */
    g2_rrect_line(GX(6.4f), GY(2.8f), 11.2f * k, 15.0f * k, 3.4f * k, t, col);
    g2_circle(GX(12.0f), GY(6.6f), 1.75f * k, col);
    g2_circle(GX(12.0f), GY(10.6f), 1.75f * k, col);
    g2_circle(GX(12.0f), GY(14.6f), 1.75f * k, col);
    g2_line_cap(GX(12.0f), GY(17.8f), GX(12.0f), GY(21.4f), t, col);
    g2_line_cap(GX(8.0f), GY(21.4f), GX(16.0f), GY(21.4f), t, col);
#undef GX
#undef GY
}

static void icon_ota(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
#define GX(v) (cx + ((v) - 12.0f) * k)
#define GY(v) (cy + ((v) - 12.0f) * k)
    float t = 1.8f * k;
    /* 铃铛 */
    float pts[14] = {
        GX(6.2f), GY(17.0f),
        GX(8.0f), GY(15.2f),
        GX(8.0f), GY(10.0f),
        GX(12.0f), GY(6.4f),
        GX(16.0f), GY(10.0f),
        GX(16.0f), GY(15.2f),
        GX(17.8f), GY(17.0f)
    };
    g2_polyline(pts, 7, t, col);
    g2_line_cap(GX(6.0f), GY(17.0f), GX(18.0f), GY(17.0f), t, col);
    g2_circle(GX(12.0f), GY(19.4f), 1.5f * k, col);
    g2_line_cap(GX(12.0f), GY(4.8f), GX(12.0f), GY(6.6f), t, col);
    /* 斜杠：屏蔽 */
    g2_line_cap(GX(3.8f), GY(4.0f), GX(20.2f), GY(20.4f), 2.1f * k, col);
#undef GX
#undef GY
}

static void icon_system(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
    float t = 2.0f * k;
    /* 齿轮：外环 + 中心孔 + 8 个齿 */
    g2_ring(cx, cy, 6.0f * k, t, col);
    g2_ring(cx, cy, 2.2f * k, 1.6f * k, col);
    for (int i = 0; i < 8; i++) {
        float ang = (float)i * 45.0f * (float)M_PI / 180.0f;
        float x0 = cx + cosf(ang) * 6.6f * k, y0 = cy + sinf(ang) * 6.6f * k;
        float x1 = cx + cosf(ang) * 9.2f * k, y1 = cy + sinf(ang) * 9.2f * k;
        g2_line_cap(x0, y0, x1, y1, t, col);
    }
}

static void icon_refresh(float cx, float cy, float size, float deg, uint32_t col)
{
    float k = size / 24.0f;
    float rot = deg * (float)M_PI / 180.0f;
    float r = 8.2f * k;
    float w = 1.9f * k;
    float a0 = -55.0f * (float)M_PI / 180.0f + rot;
    float a1 = a0 + 300.0f * (float)M_PI / 180.0f;
    float prevx = 0, prevy = 0;
    int seg = 28;
    for (int i = 0; i <= seg; i++) {
        float a = a0 + (a1 - a0) * (float)i / (float)seg;
        float x = cx + cosf(a) * r, y = cy + sinf(a) * r;
        if (i > 0) g2_line(prevx, prevy, x, y, w, col);
        if (i == 0) g2_circle(x, y, w * 0.5f, col);
        prevx = x; prevy = y;
    }
    /* 箭头（位于弧线终点，沿切线方向） */
    float ex = cx + cosf(a1) * r, ey = cy + sinf(a1) * r;
    float rx = cosf(a1), ry = sinf(a1);
    float tx = -sinf(a1), ty = cosf(a1);
    float hw = 3.0f * k, hl = 4.8f * k;
    g2_tri(ex + tx * hl, ey + ty * hl, ex + rx * hw, ey + ry * hw, ex - rx * hw, ey - ry * hw, col);
}

static void icon_power(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
    float r = 8.0f * k, w = 1.9f * k;
    float a0 = (-52.0f) * (float)M_PI / 180.0f;
    float a1 = (232.0f) * (float)M_PI / 180.0f;
    float prevx = 0, prevy = 0;
    int seg = 26;
    for (int i = 0; i <= seg; i++) {
        float a = a0 + (a1 - a0) * (float)i / (float)seg;
        float x = cx + cosf(a) * r, y = cy + sinf(a) * r;
        if (i > 0) g2_line(prevx, prevy, x, y, w, col);
        if (i == 0 || i == seg) g2_circle(x, y, w * 0.5f, col);
        prevx = x; prevy = y;
    }
    g2_line_cap(cx, cy - 10.5f * k, cx, cy - 2.0f * k, w * 1.15f, col);
}

static void icon_info(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
    g2_ring(cx, cy, 9.0f * k, 1.8f * k, col);
    g2_circle(cx, cy - 3.6f * k, 1.15f * k, col);
    g2_line_cap(cx, cy - 0.6f * k, cx, cy + 4.2f * k, 1.9f * k, col);
}

static void icon_check(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
    float pts[6] = { cx - 4.6f * k, cy + 0.4f * k, cx - 1.2f * k, cy + 3.8f * k, cx + 5.2f * k, cy - 3.6f * k };
    g2_polyline(pts, 3, 2.2f * k, col);
}

static void icon_warn(float cx, float cy, float size, uint32_t col, uint32_t bang)
{
    float k = size / 24.0f;
    g2_tri(cx, cy - 8.6f * k, cx + 9.2f * k, cy + 7.4f * k, cx - 9.2f * k, cy + 7.4f * k, col);
    g2_line_cap(cx, cy - 3.4f * k, cx, cy + 1.4f * k, 2.0f * k, bang);
    g2_circle(cx, cy + 4.2f * k, 1.15f * k, bang);
}

static void icon_chevrons_left(float cx, float cy, float size, int flip, uint32_t col)
{
    float k = size / 24.0f;
    float s = flip ? -1.0f : 1.0f;
    float w = 1.9f * k;
    float p1[6] = { cx - s * 1.5f * k, cy - 5.2f * k, cx - s * 6.0f * k, cy, cx - s * 1.5f * k, cy + 5.2f * k };
    float p2[6] = { cx + s * 4.6f * k, cy - 5.2f * k, cx + s * 0.1f * k, cy, cx + s * 4.6f * k, cy + 5.2f * k };
    g2_polyline(p1, 3, w, col);
    g2_polyline(p2, 3, w, col);
}

static void icon_home(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
#define GX(v) (cx + ((v) - 12.0f) * k)
#define GY(v) (cy + ((v) - 12.0f) * k)
    float w = 1.9f * k;
    /* 屋顶 */
    g2_line(GX(2.6f), GY(11.2f), GX(12.0f), GY(3.2f), w, col);
    g2_line(GX(12.0f), GY(3.2f), GX(21.4f), GY(11.2f), w, col);
    /* 墙体 */
    g2_line(GX(5.0f), GY(10.2f), GX(5.0f), GY(20.4f), w, col);
    g2_line(GX(19.0f), GY(10.2f), GX(19.0f), GY(20.4f), w, col);
    g2_line(GX(5.0f), GY(20.4f), GX(19.0f), GY(20.4f), w, col);
    /* 门 */
    g2_line(GX(10.0f), GY(20.4f), GX(10.0f), GY(14.6f), w, col);
    g2_line(GX(14.0f), GY(20.4f), GX(14.0f), GY(14.6f), w, col);
    g2_line(GX(10.0f), GY(14.6f), GX(14.0f), GY(14.6f), w, col);
#undef GX
#undef GY
}

static void icon_about(float cx, float cy, float size, uint32_t col)
{
    float k = size / 24.0f;
    g2_ring(cx, cy, 9.2f * k, 1.9f * k, col);
    g2_circle(cx, cy - 4.6f * k, 1.35f * k, col);
    g2_line_cap(cx, cy - 1.0f * k, cx, cy + 5.2f * k, 2.0f * k, col);
}

static void icon_page(int which, float cx, float cy, float size, uint32_t col)
{
    switch (which) {
    case IC_HOME:      icon_home(cx, cy, size, col); break;
    case IC_SPARKLES:  icon_sparkles(cx, cy, size, col); break;
    case IC_MEGAPHONE: icon_megaphone(cx, cy, size, col); break;
    case IC_FILM:      icon_film(cx, cy, size, col); break;
    case IC_FSD:       icon_fsd(cx, cy, size, col); break;
    case IC_KEY:       icon_key(cx, cy, size, col); break;
    case IC_DRIVE:     icon_drive(cx, cy, size, col); break;
    case IC_TRAFFIC:   icon_traffic(cx, cy, size, col); break;
    case IC_CHEYU:     icon_cheyu(cx, cy, size, col); break;
    case IC_OTA:       icon_ota(cx, cy, size, col); break;
    case IC_SYSTEM:    icon_system(cx, cy, size, col); break;
    case IC_ABOUT:     icon_about(cx, cy, size, col); break;
    }
}

/* ------------------------------------------------------------------ 侧栏 */
static void draw_side_restart_button(App *a, float x, float y, float w, float h, int hot, const char *label)
{
    int pressed = a->mouse_down && a->pressed_id == hot;
    int hover = a->has_mouse && pt_in((float)a->last_mx, (float)a->last_my, x, y, w, h);
    float dy = pressed ? 1.0f : 0.0f;
    g2_rrect(x, y, w, h, 10, pressed ? C_ACTION_PRESS_BG : (hover ? C_ACTION_HOVER_BG : C_ACTION_BG));
    g2_rrect_line(x, y, w, h, 10, pressed ? 2.0f : 1.0f, pressed ? C_ACTION_PRESS_LINE : (hover ? C_ACTION_HOVER_LINE : C_ACTION_LINE));
    icon_power(x + 14 + 8, y + h * 0.5f + dy, 17, C_ACTION_FG);
    text_draw(x + 14 + 16 + 8, baseline_in(y, h, 13) + dy, label, 13, 0, C_ACTION_FG);
    add_hot(a, hot, x, y, w, h);
}

static void draw_sidebar(App *a, float sw)
{
    int col = a->collapsed;
    g2_rect(0, 0, sw, (float)a->h, C_BG_SIDE);

    /* 品牌 */
    float mx = col ? (sw - 30.0f) * 0.5f : 22.0f;
    g2_rrect(mx, 26, 30, 30, 7, C_ACCENT);
    g2_rrect(mx + 6.9f, 26 + 6.9f, 7.0f, 7.0f, 1.9f, C_WHITE);
    g2_rrect(mx + 16.1f, 26 + 6.9f, 7.0f, 7.0f, 1.9f, 0xFFFFFF80u);
    g2_rrect(mx + 6.9f, 26 + 16.1f, 7.0f, 7.0f, 1.9f, 0xFFFFFF80u);
    g2_rrect(mx + 16.1f, 26 + 16.1f, 7.0f, 7.0f, 1.9f, C_WHITE);
    if (!col) {
        text_draw(63, 42, "Patch管理器", 17, 1, 0xF3F3F4FFu);
        char ver[32];
        snprintf(ver, sizeof ver, "v%s", PM_VERSION);
        text_draw(63, 62, ver, 10, 1, 0x8D9095FFu);
    }

    /* 收起按钮 */
    float cbx = col ? (sw - 34.0f) * 0.5f : 17.0f;
    float cby = 76.0f;
    int hover = a->has_mouse && pt_in((float)a->last_mx, (float)a->last_my, cbx, cby, 34, 34);
    if (hover) g2_rrect(cbx, cby, 34, 34, 9, C_COLLAPSE_HOVER_BG);
    icon_chevrons_left(cbx + 17, cby + 17, 20, col, hover ? 0xF0F0F1FFu : 0x8D9095FFu);
    add_hot(a, HOT_COLLAPSE, cbx, cby, 34, 34);

    /* 导航项 */
    for (int i = 0; i < PM_PAGE_COUNT; i++) {
        float ix = col ? 12.0f : 14.0f;
        float iw = col ? 52.0f : sw - 28.0f;
        float iy = 128.0f + i * 54.0f;
        int act = (a->page == i);
        int hov = a->has_mouse && pt_in((float)a->last_mx, (float)a->last_my, ix, iy, iw, 48);
        if (act) g2_rrect(ix, iy, iw, 48, 9, C_ACTIVE_BG);
        else if (hov) g2_rrect(ix, iy, iw, 48, 9, C_NAV_HOVER_BG);
        float icx = col ? sw * 0.5f : 14.0f + 14.0f + 10.5f;
        uint32_t ic = act ? C_WHITE : (hov ? 0xC6C8CBFFu : C_NAV_ICON);
        icon_page(PAGES[i].icon, icx, iy + 24, 22.5f, ic);
        if (!col) {
            uint32_t tc = act ? C_WHITE : (hov ? C_NAV_HOVER_FG : C_NAV);
            text_draw(62, baseline_in(iy, 48, 15), PAGES[i].title, 15, act ? 1 : 0, tc);
        }
        add_hot(a, HOT_NAV_BASE + i, ix, iy, iw, 48);
    }

    /* 其它服务重启（无 QtCar；QtCar 重启按钮保留在右上角） */
    if (!col) {
        float ry = 128.0f + PM_PAGE_COUNT * 54.0f + 22.0f;
        text_draw(24, ry + 12, "其它服务重启", 11, 1, C_SECTION);
        float bx = 14.0f, bw = sw - 28.0f;
        draw_side_restart_button(a, bx, ry + 24, bw, 46, HOT_RESTART_VEHICLE, "重启 QtCar-vehicle");
        draw_side_restart_button(a, bx, ry + 24 + 56, bw, 46, HOT_RESTART_CARSERVER, "重启 QtCar-carserver");
        draw_side_restart_button(a, bx, ry + 24 + 112, bw, 46, HOT_RESTART_CHEYU, "重启车鱼视听服务");
        draw_side_restart_button(a, bx, ry + 24 + 168, bw, 46, HOT_ENTER_SERVICE_MODE, "进入维护模式");
    }

    /* 底部连接状态：固件号 + 作者 */
    float fy = (float)a->h - 14.0f - 78.0f;
    g2_rect(col ? 12.0f : 14.0f, fy, sw - (col ? 24.0f : 28.0f), 1.0f, C_FOOT_BAR_LINE);
    if (!col) {
        int fw = text_measure(a->firmware, 15, 1);
        int aw = text_measure("作者：悦哥", 14, 0);
        text_draw((sw - (float)fw) * 0.5f, baseline_in(fy + 1, 34, 15), a->firmware, 15, 1, 0xF2F3F5FFu);
        text_draw((sw - (float)aw) * 0.5f, baseline_in(fy + 35, 30, 14), "作者：悦哥", 14, 0, 0xD6D8DBFFu);
    } else {
        int hw = text_measure("HW3", 10, 0);
        text_draw((sw - hw) * 0.5f, baseline_in(fy + 1, 78, 10), "HW3", 10, 0, C_DIM);
    }
}

/* ------------------------------------------------------------------ 主内容 */
static void draw_refresh_button(App *a, float x, float y, int hover, int active)
{
    const char *label = "刷新状态";
    int pressed = a->mouse_down && a->pressed_id == HOT_REFRESH;
    int tw = text_measure(label, 14, 0);
    float bw = 18 + 16 + 8 + tw + 18;
    float bh = 44;
    float dy = pressed ? 1.0f : 0.0f;
    g2_rrect(x, y, bw, bh, 10, pressed ? C_ACTION_PRESS_BG : ((hover && !active) ? C_ACTION_HOVER_BG : C_ACTION_BG));
    g2_rrect_line(x, y, bw, bh, 10, pressed ? 2.0f : 1.0f, pressed ? C_ACTION_PRESS_LINE : ((hover && !active) ? C_ACTION_HOVER_LINE : C_ACTION_LINE));
    float deg = active ? (float)fmod(a->now * 480.0, 360.0) : 0.0f;
    icon_refresh(x + 18 + 8, y + 22 + dy, 18, deg, active ? 0xA9ABAFu : C_ACTION_FG);
    text_draw(x + 18 + 16 + 8, baseline_in(y, bh, 14) + dy, label, 14, 0, active ? 0xA9ABAFu : C_ACTION_FG);
    add_hot(a, HOT_REFRESH, x, y, bw, bh);
}

static void draw_restart_button(App *a, float x, float y, int hover)
{
    const char *label = "重启 QtCar";
    int pressed = a->mouse_down && a->pressed_id == HOT_RESTART;
    int tw = text_measure(label, 14, 0);
    float bw = 18 + 16 + 8 + tw + 18;
    float bh = 44;
    float dy = pressed ? 1.0f : 0.0f;
    g2_rrect(x, y, bw, bh, 10, pressed ? C_ACTION_PRESS_BG : (hover ? C_ACTION_HOVER_BG : C_ACTION_BG));
    g2_rrect_line(x, y, bw, bh, 10, pressed ? 2.0f : 1.0f, pressed ? C_ACTION_PRESS_LINE : (hover ? C_ACTION_HOVER_LINE : C_ACTION_LINE));
    icon_power(x + 18 + 8, y + 22 + dy, 18, C_ACTION_FG);
    text_draw(x + 18 + 16 + 8, baseline_in(y, bh, 14) + dy, label, 14, 0, C_ACTION_FG);
    add_hot(a, HOT_RESTART, x, y, bw, bh);
}

static void draw_update_action_button(App *a, float x, float y, float w, float h,
                                      int hot, const char *label, int primary, int disabled)
{
    int pressed = !disabled && a->mouse_down && a->pressed_id == hot;
    int hover = !disabled && a->has_mouse &&
                pt_in((float)a->last_mx, (float)a->last_my, x, y, w, h);
    float dy = pressed ? 1.0f : 0.0f;
    uint32_t bg = disabled ? C_ACTION_BG : (primary ? C_ACCENT : C_ACTION_BG);
    uint32_t bg_hi = disabled ? C_ACTION_BG : (primary ? 0x5B8FF0FFu : C_ACTION_HOVER_BG);
    if (hover) bg = bg_hi;
    uint32_t line = disabled ? C_ACTION_LINE : (primary ? C_ACCENT : (hover ? C_ACTION_HOVER_LINE : C_ACTION_LINE));
    uint32_t fg = disabled ? C_DIM : (primary ? C_WHITE : C_ACTION_FG);
    g2_rrect(x, y + dy, w, h, 10, bg);
    g2_rrect_line(x, y + dy, w, h, 10, pressed ? 2.0f : 1.0f, line);
    int tw = text_measure(label, 14, 1);
    text_draw(x + (w - (float)tw) * 0.5f, baseline_in(y + dy, h, 14), label, 14, 1, fg);
    if (!disabled) add_hot(a, hot, x, y, w, h);
}

static void draw_danger_action_button(App *a, float x, float y, float w, float h,
                                      int hot, const char *label, int disabled)
{
    int pressed = !disabled && a->mouse_down && a->pressed_id == hot;
    int hover = !disabled && a->has_mouse &&
                pt_in((float)a->last_mx, (float)a->last_my, x, y, w, h);
    float dy = pressed ? 1.0f : 0.0f;
    uint32_t bg = disabled ? C_ACTION_BG : (pressed ? 0xC23F38FFu : (hover ? 0xF06A62FFu : C_ERR));
    uint32_t line = disabled ? C_ACTION_LINE : (pressed ? 0xC23F38FFu : C_ERR);
    uint32_t fg = disabled ? C_DIM : C_WHITE;
    g2_rrect(x, y + dy, w, h, 10, bg);
    g2_rrect_line(x, y + dy, w, h, 10, pressed ? 2.0f : 1.0f, line);
    int tw = text_measure(label, 14, 1);
    text_draw(x + (w - (float)tw) * 0.5f, baseline_in(y + dy, h, 14), label, 14, 1, fg);
    if (!disabled) add_hot(a, hot, x, y, w, h);
}

static void draw_empty_state(App *a, const PageDef *pg, float x, float y, float w, float *out_h)
{
    float desc_w = w - 80.0f;
    if (desc_w > 460.0f) desc_w = 460.0f;
    float desc_h = text_block_height(desc_w, 24, pg->empty_desc, 13, 0);
    float h = 46 + 58 + 20 + 24 + 9 + desc_h + 20 + 28 + 46;
    float cx = x + w * 0.5f;

    g2_rrect(x, y, w, h, 14, C_EMPTY_BG);
    g2_rrect_line(x, y, w, h, 14, 1.0f, C_EMPTY_LINE);

    /* 图标盒 */
    float ix = cx - 29, iy = y + 46;
    g2_rrect(ix, iy, 58, 58, 17, C_EMPTY_ICON_BG);
    g2_rrect_line(ix, iy, 58, 58, 17, 1.0f, C_EMPTY_ICON_LINE);
    icon_page(pg->icon, cx, iy + 29, 27, C_EMPTY_ICON_FG);

    /* 标题 */
    float ty = iy + 58 + 20;
    int tti = text_measure(pg->empty_title, 17, 1);
    text_draw(cx - tti * 0.5f, baseline_in(ty, 24, 17), pg->empty_title, 17, 1, C_EMPTY_TITLE);

    /* 描述 */
    float dy = ty + 24 + 9;
    float dy2 = text_draw_block(cx, dy, desc_w, 24, pg->empty_desc, 13, 0, C_EMPTY_DESC, 1);

    /* 胶囊 */
    int mw = text_measure(pg->empty_meta, 12, 0);
    float pw = 12 + 13 + 7 + mw + 12;
    float px = cx - pw * 0.5f, py = dy2 + 20;
    g2_rrect(px, py, pw, 28, 14, C_META_BG);
    g2_rrect_line(px, py, pw, 28, 14, 1.0f, C_META_LINE);
    icon_info(px + 12 + 6.5f, py + 14, 14, C_META_FG);
    text_draw(px + 12 + 13 + 7, baseline_in(py, 28, 12), pg->empty_meta, 12, 0, C_META_FG);

    *out_h = h;
    (void)a;
}

/* ------------------------------------------------------------------ 欢迎动画控制面板 */
static void draw_switch(float x, float y, float w, float h, int on, int hover, int disabled)
{
    uint32_t track, knob;
    if (disabled) {
        /* 未知状态：置灰不可操作 */
        track = 0x2C2F35FFu;
        knob = 0x7C818AFFu;
    } else {
        if (on) track = hover ? 0x4E78EEFFu : C_ACCENT;
        else track = hover ? 0x4A4E55FFu : 0x3A3D42FFu;
        knob = 0xFFFFFFFFu;
    }
    g2_rrect(x, y, w, h, h * 0.5f, track);
    float kr = h * 0.5f - 3.0f;
    float kx = on ? (x + w - h * 0.5f) : (x + h * 0.5f);
    g2_circle(kx, y + h * 0.5f, kr, knob);
}

static int patch_err_missing(const char *err)
{
    static const char prefix[] = "补丁文件不存在";
    return err && strncmp(err, prefix, sizeof prefix - 1) == 0;
}

static void patch_display_basename(const char *path, char *out, size_t cap)
{
    if (!out || cap == 0) return;
    if (!path) { out[0] = 0; return; }
    const char *b = strrchr(path, '/');
    b = b ? b + 1 : path;
    snprintf(out, cap, "%s", b);
}

static void page_patch_status_calc(int page, int *s)
{
    for (int i = 0; i < PM_PAGE_FILES_MAX; i++) s[i] = -1;
    switch (page) {
    case 1:
        s[0] = patch_file_mount_status(patch_path_gui());
        break;
    case 2:
        s[0] = patch_file_mount_status(patch_path_gui());
        s[1] = patch_file_mount_status(theater_patch_path_for(THEATER_PATCH_FILE_CHROMIUM));
        break;
    case 3:
        s[0] = patch_file_mount_status(patch_path_gui());
        s[1] = patch_file_mount_status(ap_patch_path_for(AP_PATCH_FILE_VAPI));
        break;
    case 4:
        s[0] = patch_file_mount_status(fsd_ctrl_patch_path_for(FSD_CTRL_FILE_GUI));
        s[1] = patch_file_mount_status(fsd_ctrl_patch_path_for(FSD_CTRL_FILE_VAPI));
        break;
    case 5:
        s[0] = patch_file_mount_status(drive_patch_path());
        break;
    case 6:
        s[0] = patch_file_mount_status(tls_patch_path_for(TLS_PATCH_FILE_GUI));
        s[1] = patch_file_mount_status(tls_patch_path_for(TLS_PATCH_FILE_VAPI));
        break;
    case 7:
        s[0] = patch_file_mount_status(ota_patch_path());
        break;
    case 8:
        s[0] = patch_file_mount_status(sys_patch_path_for(SYS_PATCH_FILE_UTILS));
        s[1] = patch_file_mount_status(sys_patch_path_for(SYS_PATCH_FILE_GUI));
        s[2] = patch_file_mount_status(sys_patch_path_for(SYS_PATCH_FILE_VAPI));
        s[3] = patch_file_mount_status(sys_patch_path_for(SYS_PATCH_FILE_SERVER));
        break;
    default:
        break;
    }
}

static void refresh_page_patch_status(App *a)
{
    for (int p = 1; p < PM_PAGE_COUNT; p++)
        page_patch_status_calc(p, a->page_file_status[p]);
}

static void draw_patch_status_after(float x, float y, int status)
{
    float cy = y + 10.0f;
    if (status == PATCH_FILE_MOUNTED) {
        g2_ring(x + 10.0f, cy, 9.0f, 1.8f, C_OK);
        icon_check(x + 10.0f, cy, 20.0f, C_OK);
    } else if (status == PATCH_FILE_MISSING) {
        g2_ring(x + 10.0f, cy, 9.0f, 1.8f, C_ERR);
        g2_line_cap(x + 6.2f, cy - 3.8f, x + 13.8f, cy + 3.8f, 2.2f, C_ERR);
        g2_line_cap(x + 13.8f, cy - 3.8f, x + 6.2f, cy + 3.8f, 2.2f, C_ERR);
    } else {
        icon_warn(x + 10.0f, cy, 17.0f, C_WARN, C_EMPTY_BG);
        text_draw(x + 26.0f, baseline_in(y, 20, 12), "已存在但未挂载，修改不会生效", 12, 0, C_WARN);
    }
}

static void draw_patch_file_line(float x, float y, const char *text, int status)
{
    text_draw(x, baseline_in(y, 20, 12), text, 12, 0, C_MUTED);
    float tw = (float)text_measure(text, 12, 0);
    draw_patch_status_after(x + tw + 10.0f, y, status);
}

static float draw_patch_header_rows(float x, float y, const char *name1, int st1,
                                    const char *name2, int st2)
{
    char line[320];
    snprintf(line, sizeof line, "补丁文件：%s", name1);
    draw_patch_file_line(x, y, line, st1);
    if (!name2) return 26.0f;
    float indent = (float)text_measure("补丁文件：", 12, 0);
    draw_patch_file_line(x + indent, y + 26.0f, name2, st2);
    return 52.0f;
}

static float draw_patch_files_rows(float x, float y, const char *const *names,
                                   const int *statuses, int n)
{
    char line[320];
    float indent = (float)text_measure("补丁文件：", 12, 0);
    for (int i = 0; i < n; i++) {
        if (i == 0) {
            snprintf(line, sizeof line, "补丁文件：%s", names[i]);
            draw_patch_file_line(x, y, line, statuses[i]);
        } else {
            draw_patch_file_line(x + indent, y + 26.0f * i, names[i], statuses[i]);
        }
    }
    return 26.0f * n;
}

static void draw_personal_control(App *a, float x, float y, float w, float *out_h)
{
    PersonalPatches *wp = &a->personal;
    const float pad = 24.0f;
    const float row_h = 172.0f;
    const float sw_w = 56.0f, sw_h = 32.0f;
    float inner_w = w - pad * 2;

    int total = PERSONAL_PATCH_COUNT;
    int on_n = wp->on_n;
    int unknown_n = wp->unknown_n;

    char file_name[128];
    patch_display_basename(patch_path_gui(), file_name, sizeof file_name);
    char summary[64];
    snprintf(summary, sizeof summary, "已开启 %d / %d", on_n, total);


    int summary_w = text_measure(summary, 12, 0);
    float file_w = inner_w - (float)summary_w - 18.0f;
    if (file_w < 120.0f) file_w = 120.0f;
    float file_h = 26.0f;
    float rows_h = total * row_h;
    float h = 16 + file_h + 14 + 1 + 8 + rows_h + 16;

    g2_rrect(x, y, w, h, 14, C_EMPTY_BG);
    g2_rrect_line(x, y, w, h, 14, 1.0f, C_EMPTY_LINE);

    float ty = y + 16;
    draw_patch_header_rows(x + pad, ty, file_name, a->page_file_status[a->page][0], NULL, -1);
    text_draw(x + w - pad - summary_w, baseline_in(ty, 20, 12), summary, 12, 0,
              unknown_n ? C_WARN : (on_n == total ? C_OK : C_MUTED));

    float div_y = ty + file_h + 14;
    g2_rect(x + pad, div_y, inner_w, 1, C_RULE);
    float ry = div_y + 1 + 8;

    for (int i = 0; i < PERSONAL_PATCH_COUNT; i++) {
        const PersonalPatchDef *d = &PERSONAL_PATCH_DEFS[i];
        PersonalPatchItem *it = &wp->items[i];
        int unknown = (it->state != 0 && it->state != 1);
        int nw = d->write_n;
        if (nw < 1) nw = 1;
        if (nw > PERSONAL_MAX_WRITES) nw = PERSONAL_MAX_WRITES;

        if (i) g2_rect(x + pad, ry, inner_w, 1, C_RULE);

        float pill_w = 48.0f, pill_h = 30.0f;
        float px = x + pad, py = ry + 17.0f;
        g2_rrect(px, py, pill_w, pill_h, 15, C_EMPTY_ICON_BG);
        g2_rrect_line(px, py, pill_w, pill_h, 15, 1.0f, C_EMPTY_ICON_LINE);
        int idw = text_measure(d->id, 13, 1);
        text_draw(px + (pill_w - idw) * 0.5f, baseline_in(py, pill_h, 13), d->id, 13, 1, C_EMPTY_ICON_FG);

        float tx = px + pill_w + 14.0f;
        text_draw(tx, baseline_in(ry + 10, 30, 16), d->title, 16, 1, C_EMPTY_TITLE);
        text_draw(tx, baseline_in(ry + 44, 26, 12), d->func, 12, 0, C_BODY);

        char detail_line[320];
        uint32_t detail_col = C_MUTED;
        if (it->ok) {
            snprintf(detail_line, sizeof detail_line, "%s", d->detail);
        } else if (patch_err_missing(it->err)) {
            snprintf(detail_line, sizeof detail_line, "%s", it->err);
            detail_col = C_WARN;
        } else {
            snprintf(detail_line, sizeof detail_line, "读取失败：%.120s", it->err[0] ? it->err : "未知错误");
            detail_col = C_ERR;
        }
        text_draw(tx, baseline_in(ry + 74, 26, 12), detail_line, 12, 0, detail_col);

        char read_line[160];
        uint32_t read_col;
        if (!it->ok) {
            if (patch_err_missing(it->err)) {
                snprintf(read_line, sizeof read_line, "当前读取：已跳过（补丁文件不存在）");
                read_col = C_WARN;
            } else {
                snprintf(read_line, sizeof read_line, "当前读取：读取失败");
                read_col = C_ERR;
            }
        } else if (nw > 1) {
            if (it->state == 1) {
                snprintf(read_line, sizeof read_line, "当前读取：%d 处均为补丁值", nw);
                read_col = C_OK;
            } else if (it->state == 0) {
                snprintf(read_line, sizeof read_line, "当前读取：%d 处均为原厂值", nw);
                read_col = C_BODY;
            } else {
                snprintf(read_line, sizeof read_line, "当前读取：%d 处值不一致，开关已禁用", nw);
                read_col = C_WARN;
            }
        } else if (it->state == 1) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（补丁值）", it->code);
            read_col = C_OK;
        } else if (it->state == 0) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（原厂值）", it->code);
            read_col = C_BODY;
        } else {
            snprintf(read_line, sizeof read_line, "当前读取：%s（未知值，开关已禁用）", it->code);
            read_col = C_WARN;
        }
        text_draw(tx, baseline_in(ry + 104, 26, 12), read_line, 12, 0, read_col);

        char off_line[260];
        if (nw == 1) {
            snprintf(off_line, sizeof off_line, "偏移 %ld（0x%lX）· %s → %s",
                     d->w[0].offset, (unsigned long)d->w[0].offset, d->w[0].orig, d->w[0].applied);
        } else {
            size_t p = 0;
            p += (size_t)snprintf(off_line + p, sizeof off_line - p, "偏移 ");
            for (int j = 0; j < nw && p < sizeof off_line; j++) {
                p += (size_t)snprintf(off_line + p, sizeof off_line - p, "%s%ld",
                                      j ? " / " : "", d->w[j].offset);
            }
            if (p < sizeof off_line)
                snprintf(off_line + p, sizeof off_line - p, "（%d 处）", nw);
        }
        text_draw(tx, baseline_in(ry + 134, 26, 11), off_line, 11, 0, C_DIM);

        float sw_x = x + w - pad - sw_w;
        float sw_y = ry + 24.0f;
        int hov = !unknown && a->has_mouse &&
                  pt_in((float)a->last_mx, (float)a->last_my, x, ry, w, row_h);
        draw_switch(sw_x, sw_y, sw_w, sw_h, it->state == 1, hov, unknown);

        const char *state_txt;
        uint32_t state_col;
        if (it->state == 1) { state_txt = "已开启"; state_col = C_OK; }
        else if (it->state == 0) { state_txt = "已关闭"; state_col = C_MUTED; }
        else { state_txt = "未知"; state_col = C_WARN; }
        int stw = text_measure(state_txt, 12, 0);
        text_draw(x + w - pad - stw, baseline_in(ry + 66, 26, 12), state_txt, 12, 0, state_col);

        add_hot(a, HOT_PERSONAL_SWITCH_BASE + i, x, ry, w, row_h);
        ry += row_h;
    }

    *out_h = h;
}

/* OTA屏蔽与弹窗页：4 个机器码补丁开关 */
static void draw_ota_control(App *a, float x, float y, float w, float *out_h)
{
    OtaPatches *op = &a->ota;
    const float pad = 24.0f;
    const float row_h = 172.0f;
    const float sw_w = 56.0f, sw_h = 32.0f;
    float inner_w = w - pad * 2;

    char file_name[128];
    patch_display_basename(ota_patch_path(), file_name, sizeof file_name);
    char summary[64];
    snprintf(summary, sizeof summary, "已开启 %d / %d", op->on_n, OTA_PATCH_COUNT);


    int summary_w = text_measure(summary, 12, 0);
    float file_w = inner_w - (float)summary_w - 18.0f;
    if (file_w < 120.0f) file_w = 120.0f;
    float file_h = 26.0f;
    float rows_h = OTA_PATCH_COUNT * row_h;
    float h = 16 + file_h + 14 + 1 + 8 + rows_h + 16;

    g2_rrect(x, y, w, h, 14, C_EMPTY_BG);
    g2_rrect_line(x, y, w, h, 14, 1.0f, C_EMPTY_LINE);

    float ty = y + 16;
    draw_patch_header_rows(x + pad, ty, file_name, a->page_file_status[a->page][0], NULL, -1);
    text_draw(x + w - pad - summary_w, baseline_in(ty, 20, 12), summary, 12, 0,
              op->unknown_n ? C_WARN : (op->on_n == OTA_PATCH_COUNT ? C_OK : C_MUTED));

    float div_y = ty + file_h + 14;
    g2_rect(x + pad, div_y, inner_w, 1, C_RULE);
    float ry = div_y + 1 + 8;

    for (int i = 0; i < OTA_PATCH_COUNT; i++) {
        const OtaPatchDef *d = &OTA_PATCH_DEFS[i];
        OtaPatchItem *it = &op->items[i];
        int unknown = (it->state != 0 && it->state != 1);

        if (i) g2_rect(x + pad, ry, inner_w, 1, C_RULE);

        /* 左侧序号徽标 */
        float pill_w = 48.0f, pill_h = 30.0f;
        float px = x + pad, py = ry + 17.0f;
        g2_rrect(px, py, pill_w, pill_h, 15, C_EMPTY_ICON_BG);
        g2_rrect_line(px, py, pill_w, pill_h, 15, 1.0f, C_EMPTY_ICON_LINE);
        int idw = text_measure(d->id, 13, 1);
        text_draw(px + (pill_w - idw) * 0.5f, baseline_in(py, pill_h, 13), d->id, 13, 1, C_EMPTY_ICON_FG);

        float tx = px + pill_w + 14.0f;
        text_draw(tx, baseline_in(ry + 10, 30, 16), d->title, 16, 1, C_EMPTY_TITLE);
        text_draw(tx, baseline_in(ry + 44, 26, 12), d->func, 12, 0, C_BODY);

        char detail_line[320];
        uint32_t detail_col = C_MUTED;
        if (it->ok) {
            snprintf(detail_line, sizeof detail_line, "%s", d->detail);
        } else if (patch_err_missing(it->err)) {
            snprintf(detail_line, sizeof detail_line, "%s", it->err);
            detail_col = C_WARN;
        } else {
            snprintf(detail_line, sizeof detail_line, "读取失败：%.120s", it->err[0] ? it->err : "未知错误");
            detail_col = C_ERR;
        }
        text_draw(tx, baseline_in(ry + 74, 26, 12), detail_line, 12, 0, detail_col);

        /* 实际从补丁文件读出的 8 位机器码 */
        char read_line[128];
        uint32_t read_col;
        if (!it->ok) {
            if (patch_err_missing(it->err)) {
                snprintf(read_line, sizeof read_line, "当前读取：已跳过（补丁文件不存在）");
                read_col = C_WARN;
            } else {
                snprintf(read_line, sizeof read_line, "当前读取：读取失败");
                read_col = C_ERR;
            }
        } else if (it->state == 1) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（补丁值）", it->code);
            read_col = C_OK;
        } else if (it->state == 0) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（原厂值）", it->code);
            read_col = C_BODY;
        } else {
            snprintf(read_line, sizeof read_line, "当前读取：%s（未知值，开关已禁用）", it->code);
            read_col = C_WARN;
        }
        text_draw(tx, baseline_in(ry + 104, 26, 12), read_line, 12, 0, read_col);

        char off_line[200];
        snprintf(off_line, sizeof off_line, "偏移 %ld（0x%lX） · 原厂 %s → 补丁 %s",
                 d->offset, (unsigned long)d->offset, d->orig, d->applied);
        text_draw(tx, baseline_in(ry + 134, 26, 12), off_line, 12, 0, C_DIM);

        /* 右侧开关与状态 */
        float sw_x = x + w - pad - sw_w;
        float sw_y = ry + 24.0f;
        int hov = !unknown && a->has_mouse &&
                  pt_in((float)a->last_mx, (float)a->last_my, x, ry, w, row_h);
        draw_switch(sw_x, sw_y, sw_w, sw_h, it->state == 1, hov, unknown);

        const char *state_txt;
        uint32_t state_col;
        if (it->state == 1) { state_txt = "已开启"; state_col = C_OK; }
        else if (it->state == 0) { state_txt = "已关闭"; state_col = C_MUTED; }
        else { state_txt = "未知"; state_col = C_WARN; }
        int stw = text_measure(state_txt, 12, 0);
        text_draw(x + w - pad - stw, baseline_in(ry + 66, 26, 12), state_txt, 12, 0, state_col);

        add_hot(a, HOT_OTA_SWITCH_BASE + i, x, ry, w, row_h);
        ry += row_h;
    }

    *out_h = h;
}

/* 辅助驾驶页：FSD 控制权 + 智能召唤距离 2 个机器码补丁开关 */
static void draw_ap_control(App *a, float x, float y, float w, float *out_h)
{
    ApPatches *fp = &a->ap;
    const float pad = 24.0f;
    const float row_h = 172.0f;
    const float sw_w = 56.0f, sw_h = 32.0f;
    float inner_w = w - pad * 2;

    char file_name1[128], file_name2[128];
    patch_display_basename(ap_patch_path_for(AP_PATCH_FILE_NAME), file_name1, sizeof file_name1);
    patch_display_basename(ap_patch_path_for(AP_PATCH_FILE_VAPI), file_name2, sizeof file_name2);
    char summary[64];
    snprintf(summary, sizeof summary, "已开启 %d / %d", fp->on_n, AP_PATCH_COUNT);


    int summary_w = text_measure(summary, 12, 0);
    float file_w = inner_w - (float)summary_w - 18.0f;
    if (file_w < 120.0f) file_w = 120.0f;
    float file_h = 52.0f; /* 两行补丁文件名 + 各自状态 */
    float rows_h = AP_PATCH_COUNT * row_h;
    float h = 16 + file_h + 14 + 1 + 8 + rows_h + 16;

    g2_rrect(x, y, w, h, 14, C_EMPTY_BG);
    g2_rrect_line(x, y, w, h, 14, 1.0f, C_EMPTY_LINE);

    float ty = y + 16;
    draw_patch_header_rows(x + pad, ty, file_name1, a->page_file_status[a->page][0],
                           file_name2, a->page_file_status[a->page][1]);
    text_draw(x + w - pad - summary_w, baseline_in(ty, 20, 12), summary, 12, 0,
              fp->unknown_n ? C_WARN : (fp->on_n == AP_PATCH_COUNT ? C_OK : C_MUTED));

    float div_y = ty + file_h + 14;
    g2_rect(x + pad, div_y, inner_w, 1, C_RULE);
    float ry = div_y + 1 + 8;

    for (int i = 0; i < AP_PATCH_COUNT; i++) {
        const ApPatchDef *d = &AP_PATCH_DEFS[i];
        ApPatchItem *it = &fp->items[i];
        int unknown = (it->state != 0 && it->state != 1);
        int nw = d->write_n;
        if (nw < 1) nw = 1;
        if (nw > AP_MAX_WRITES) nw = AP_MAX_WRITES;

        if (i) g2_rect(x + pad, ry, inner_w, 1, C_RULE);

        float pill_w = 48.0f, pill_h = 30.0f;
        float px = x + pad, py = ry + 17.0f;
        g2_rrect(px, py, pill_w, pill_h, 15, C_EMPTY_ICON_BG);
        g2_rrect_line(px, py, pill_w, pill_h, 15, 1.0f, C_EMPTY_ICON_LINE);
        int idw = text_measure(d->id, 13, 1);
        text_draw(px + (pill_w - idw) * 0.5f, baseline_in(py, pill_h, 13), d->id, 13, 1, C_EMPTY_ICON_FG);

        float tx = px + pill_w + 14.0f;
        text_draw(tx, baseline_in(ry + 10, 30, 15), d->title, 15, 1, C_EMPTY_TITLE);
        text_draw(tx, baseline_in(ry + 44, 26, 12), d->func, 12, 0, C_BODY);

        char detail_line[320];
        uint32_t detail_col = C_MUTED;
        if (it->ok) {
            snprintf(detail_line, sizeof detail_line, "%s", d->detail);
        } else if (patch_err_missing(it->err)) {
            snprintf(detail_line, sizeof detail_line, "%s", it->err);
            detail_col = C_WARN;
        } else {
            snprintf(detail_line, sizeof detail_line, "读取失败：%.120s", it->err[0] ? it->err : "未知错误");
            detail_col = C_ERR;
        }
        text_draw(tx, baseline_in(ry + 74, 26, 12), detail_line, 12, 0, detail_col);

        char read_line[160];
        uint32_t read_col;
        if (!it->ok) {
            if (patch_err_missing(it->err)) {
                snprintf(read_line, sizeof read_line, "当前读取：已跳过（补丁文件不存在）");
                read_col = C_WARN;
            } else {
                snprintf(read_line, sizeof read_line, "当前读取：读取失败");
                read_col = C_ERR;
            }
        } else if (nw > 1) {
            if (it->state == 1) {
                snprintf(read_line, sizeof read_line, "当前读取：%d 处均为补丁值", nw);
                read_col = C_OK;
            } else if (it->state == 0) {
                snprintf(read_line, sizeof read_line, "当前读取：%d 处均为原厂值", nw);
                read_col = C_BODY;
            } else {
                snprintf(read_line, sizeof read_line, "当前读取：%d 处值不一致，开关已禁用", nw);
                read_col = C_WARN;
            }
        } else if (it->state == 1) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（补丁值）", it->code);
            read_col = C_OK;
        } else if (it->state == 0) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（原厂值）", it->code);
            read_col = C_BODY;
        } else {
            snprintf(read_line, sizeof read_line, "当前读取：%s（未知值，开关已禁用）", it->code);
            read_col = C_WARN;
        }
        text_draw(tx, baseline_in(ry + 104, 26, 12), read_line, 12, 0, read_col);

        char off_line[260];
        if (nw == 1) {
            snprintf(off_line, sizeof off_line, "偏移 %ld（0x%lX）· %s → %s",
                     d->w[0].offset, (unsigned long)d->w[0].offset, d->w[0].orig, d->w[0].applied);
        } else {
            size_t p = 0;
            p += (size_t)snprintf(off_line + p, sizeof off_line - p, "偏移 ");
            const char *last_file = NULL;
            for (int j = 0; j < nw && p < sizeof off_line; j++) {
                const char *f = d->w[j].file ? d->w[j].file : AP_PATCH_FILE_NAME;
                int is_vapi = strstr(f, "VAPI") != NULL;
                if (j == 0) {
                    p += (size_t)snprintf(off_line + p, sizeof off_line - p, "%s %ld",
                                          is_vapi ? "VAPI" : "GUI", d->w[j].offset);
                } else if (strcmp(f, last_file) != 0) {
                    p += (size_t)snprintf(off_line + p, sizeof off_line - p, " · %s %ld",
                                          is_vapi ? "VAPI" : "GUI", d->w[j].offset);
                } else {
                    p += (size_t)snprintf(off_line + p, sizeof off_line - p, " / %ld",
                                          d->w[j].offset);
                }
                last_file = f;
            }
            if (p < sizeof off_line)
                snprintf(off_line + p, sizeof off_line - p, "（%d 处 × %dB）", nw, d->w[0].len);
        }
        text_draw(tx, baseline_in(ry + 134, 26, 11), off_line, 11, 0, C_DIM);

        float sw_x = x + w - pad - sw_w;
        float sw_y = ry + 24.0f;
        int hov = !unknown && a->has_mouse &&
                  pt_in((float)a->last_mx, (float)a->last_my, x, ry, w, row_h);
        draw_switch(sw_x, sw_y, sw_w, sw_h, it->state == 1, hov, unknown);

        const char *state_txt;
        uint32_t state_col;
        if (it->state == 1) { state_txt = "已开启"; state_col = C_OK; }
        else if (it->state == 0) { state_txt = "已关闭"; state_col = C_MUTED; }
        else { state_txt = "未知"; state_col = C_WARN; }
        int stw = text_measure(state_txt, 12, 0);
        text_draw(x + w - pad - stw, baseline_in(ry + 66, 26, 12), state_txt, 12, 0, state_col);

        add_hot(a, HOT_AP_SWITCH + i, x, ry, w, row_h);
        ry += row_h;
    }

    *out_h = h;
}

/* FSD控制权页：12 个独立开关（每个函数写入 GUI + VAPI 各 1 处） */
static void draw_fsd_ctrl_control(App *a, float x, float y, float w, float *out_h)
{
    FsdCtrlPatches *cp = &a->fsd_ctrl;
    const float pad = 24.0f;
    const float row_h = 172.0f;
    const float sw_w = 56.0f, sw_h = 32.0f;
    float inner_w = w - pad * 2;

    char file_name1[128], file_name2[128];
    patch_display_basename(fsd_ctrl_patch_path_for(FSD_CTRL_FILE_GUI), file_name1, sizeof file_name1);
    patch_display_basename(fsd_ctrl_patch_path_for(FSD_CTRL_FILE_VAPI), file_name2, sizeof file_name2);
    char summary[64];
    snprintf(summary, sizeof summary, "已开启 %d / %d", cp->on_n, FSD_CTRL_PATCH_COUNT);

    int summary_w = text_measure(summary, 12, 0);
    float file_h = 52.0f; /* 两行补丁文件名 + 各自状态 */
    float rows_h = FSD_CTRL_PATCH_COUNT * row_h;
    float h = 16 + file_h + 14 + 1 + 8 + rows_h + 16;

    g2_rrect(x, y, w, h, 14, C_EMPTY_BG);
    g2_rrect_line(x, y, w, h, 14, 1.0f, C_EMPTY_LINE);

    float ty = y + 16;
    draw_patch_header_rows(x + pad, ty, file_name1, a->page_file_status[a->page][0],
                           file_name2, a->page_file_status[a->page][1]);
    text_draw(x + w - pad - summary_w, baseline_in(ty, 20, 12), summary, 12, 0,
              cp->unknown_n ? C_WARN : (cp->on_n == FSD_CTRL_PATCH_COUNT ? C_OK : C_MUTED));

    float div_y = ty + file_h + 14;
    g2_rect(x + pad, div_y, inner_w, 1, C_RULE);
    float ry = div_y + 1 + 8;

    for (int i = 0; i < FSD_CTRL_PATCH_COUNT; i++) {
        const FsdCtrlPatchDef *d = &FSD_CTRL_PATCH_DEFS[i];
        FsdCtrlPatchItem *it = &cp->items[i];
        int unknown = (it->state != 0 && it->state != 1);
        int nw = d->write_n;
        if (nw < 1) nw = 1;
        if (nw > FSD_CTRL_MAX_WRITES) nw = FSD_CTRL_MAX_WRITES;

        if (i) g2_rect(x + pad, ry, inner_w, 1, C_RULE);

        float pill_w = 48.0f, pill_h = 30.0f;
        float px = x + pad, py = ry + 17.0f;
        g2_rrect(px, py, pill_w, pill_h, 15, C_EMPTY_ICON_BG);
        g2_rrect_line(px, py, pill_w, pill_h, 15, 1.0f, C_EMPTY_ICON_LINE);
        int idw = text_measure(d->id, 13, 1);
        text_draw(px + (pill_w - idw) * 0.5f, baseline_in(py, pill_h, 13), d->id, 13, 1, C_EMPTY_ICON_FG);

        float tx = px + pill_w + 14.0f;
        text_draw(tx, baseline_in(ry + 10, 30, 15), d->title, 15, 1, C_EMPTY_TITLE);
        text_draw(tx, baseline_in(ry + 44, 26, 12), d->func, 12, 0, C_BODY);

        char detail_line[320];
        uint32_t detail_col = C_MUTED;
        if (it->ok) {
            snprintf(detail_line, sizeof detail_line, "%s", d->detail);
        } else if (patch_err_missing(it->err)) {
            snprintf(detail_line, sizeof detail_line, "%s", it->err);
            detail_col = C_WARN;
        } else {
            snprintf(detail_line, sizeof detail_line, "读取失败：%.120s", it->err[0] ? it->err : "未知错误");
            detail_col = C_ERR;
        }
        text_draw(tx, baseline_in(ry + 74, 26, 12), detail_line, 12, 0, detail_col);

        char read_line[200];
        uint32_t read_col;
        if (!it->ok) {
            if (patch_err_missing(it->err)) {
                snprintf(read_line, sizeof read_line, "当前读取：已跳过（补丁文件不存在）");
                read_col = C_WARN;
            } else {
                snprintf(read_line, sizeof read_line, "当前读取：读取失败");
                read_col = C_ERR;
            }
        } else if (it->state == 1) {
            snprintf(read_line, sizeof read_line, "当前读取：%d 处均为补丁值", nw);
            read_col = C_OK;
        } else if (it->state == 0) {
            snprintf(read_line, sizeof read_line, "当前读取：%d 处均为原厂值", nw);
            read_col = C_BODY;
        } else {
            snprintf(read_line, sizeof read_line,
                     "当前读取：%d 补丁 / %d 原厂 / %d 异常，开关已禁用",
                     it->applied_n, it->orig_n, it->bad_n);
            read_col = C_WARN;
        }
        text_draw(tx, baseline_in(ry + 104, 26, 12), read_line, 12, 0, read_col);

        char off_line[200];
        long gui_off = (d->write_n >= 1) ? d->w[0].offset : 0;
        long vapi_off = (d->write_n >= 2) ? d->w[1].offset : 0;
        const char *orig_code = (d->write_n >= 1) ? d->w[0].orig : "";
        const char *applied_code = (d->write_n >= 1) ? d->w[0].applied : "";
        snprintf(off_line, sizeof off_line, "GUI %ld / VAPI %ld · %s → %s",
                 gui_off, vapi_off, orig_code, applied_code);
        text_draw(tx, baseline_in(ry + 134, 26, 11), off_line, 11, 0, C_DIM);

        float sw_x = x + w - pad - sw_w;
        float sw_y = ry + 24.0f;
        int hov = !unknown && a->has_mouse &&
                  pt_in((float)a->last_mx, (float)a->last_my, x, ry, w, row_h);
        draw_switch(sw_x, sw_y, sw_w, sw_h, it->state == 1, hov, unknown);

        const char *state_txt;
        uint32_t state_col;
        if (it->state == 1) { state_txt = "已开启"; state_col = C_OK; }
        else if (it->state == 0) { state_txt = "已关闭"; state_col = C_MUTED; }
        else { state_txt = "未知"; state_col = C_WARN; }
        int stw = text_measure(state_txt, 12, 0);
        text_draw(x + w - pad - stw, baseline_in(ry + 66, 26, 12), state_txt, 12, 0, state_col);

        add_hot(a, HOT_FSD_CTRL_SWITCH_BASE + i, x, ry, w, row_h);
        ry += row_h;
    }

    *out_h = h;
}

/* 驾驶动态页：2 个机器码补丁开关（P06 牵引力控制滑块 + P10 加速模式多档位） */
static void draw_drive_control(App *a, float x, float y, float w, float *out_h)
{
    DrivePatches *dp = &a->drive;
    const float pad = 24.0f;
    const float row_h = 172.0f;
    const float sw_w = 56.0f, sw_h = 32.0f;
    float inner_w = w - pad * 2;

    char file_name[128];
    patch_display_basename(drive_patch_path(), file_name, sizeof file_name);
    char summary[64];
    snprintf(summary, sizeof summary, "已开启 %d / %d", dp->on_n, DRIVE_PATCH_COUNT);


    int summary_w = text_measure(summary, 12, 0);
    float file_w = inner_w - (float)summary_w - 18.0f;
    if (file_w < 120.0f) file_w = 120.0f;
    float file_h = 26.0f;
    float rows_h = DRIVE_PATCH_COUNT * row_h;
    float h = 16 + file_h + 14 + 1 + 8 + rows_h + 16;

    g2_rrect(x, y, w, h, 14, C_EMPTY_BG);
    g2_rrect_line(x, y, w, h, 14, 1.0f, C_EMPTY_LINE);

    float ty = y + 16;
    draw_patch_header_rows(x + pad, ty, file_name, a->page_file_status[a->page][0], NULL, -1);
    text_draw(x + w - pad - summary_w, baseline_in(ty, 20, 12), summary, 12, 0,
              dp->unknown_n ? C_WARN : (dp->on_n == DRIVE_PATCH_COUNT ? C_OK : C_MUTED));

    float div_y = ty + file_h + 14;
    g2_rect(x + pad, div_y, inner_w, 1, C_RULE);
    float ry = div_y + 1 + 8;

    for (int i = 0; i < DRIVE_PATCH_COUNT; i++) {
        const DrivePatchDef *d = &DRIVE_PATCH_DEFS[i];
        DrivePatchItem *it = &dp->items[i];
        int unknown = (it->state != 0 && it->state != 1);

        if (i) g2_rect(x + pad, ry, inner_w, 1, C_RULE);

        float pill_w = 48.0f, pill_h = 30.0f;
        float px = x + pad, py = ry + 17.0f;
        g2_rrect(px, py, pill_w, pill_h, 15, C_EMPTY_ICON_BG);
        g2_rrect_line(px, py, pill_w, pill_h, 15, 1.0f, C_EMPTY_ICON_LINE);
        int idw = text_measure(d->id, 13, 1);
        text_draw(px + (pill_w - idw) * 0.5f, baseline_in(py, pill_h, 13), d->id, 13, 1, C_EMPTY_ICON_FG);

        float tx = px + pill_w + 14.0f;
        text_draw(tx, baseline_in(ry + 10, 30, 15), d->title, 15, 1, C_EMPTY_TITLE);
        text_draw(tx, baseline_in(ry + 44, 26, 12), d->func, 12, 0, C_BODY);

        char detail_line[320];
        uint32_t detail_col = C_MUTED;
        if (it->ok) {
            snprintf(detail_line, sizeof detail_line, "%s", d->detail);
        } else if (patch_err_missing(it->err)) {
            snprintf(detail_line, sizeof detail_line, "%s", it->err);
            detail_col = C_WARN;
        } else {
            snprintf(detail_line, sizeof detail_line, "读取失败：%.120s", it->err[0] ? it->err : "未知错误");
            detail_col = C_ERR;
        }
        text_draw(tx, baseline_in(ry + 74, 26, 12), detail_line, 12, 0, detail_col);

        char read_line[160];
        uint32_t read_col;
        if (!it->ok) {
            if (patch_err_missing(it->err)) {
                snprintf(read_line, sizeof read_line, "当前读取：已跳过（补丁文件不存在）");
                read_col = C_WARN;
            } else {
                snprintf(read_line, sizeof read_line, "当前读取：读取失败");
                read_col = C_ERR;
            }
        } else if (it->state == 1) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（补丁值）", it->code);
            read_col = C_OK;
        } else if (it->state == 0) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（原厂值）", it->code);
            read_col = C_BODY;
        } else {
            snprintf(read_line, sizeof read_line, "当前读取：%s（未知值，开关已禁用）", it->code);
            read_col = C_WARN;
        }
        text_draw(tx, baseline_in(ry + 104, 26, 12), read_line, 12, 0, read_col);

        char off_line[360];
        size_t op = 0;
        int dnw = d->write_n;
        if (dnw < 1) dnw = 1;
        if (dnw > DRIVE_MAX_WRITES) dnw = DRIVE_MAX_WRITES;
        op += (size_t)snprintf(off_line + op, sizeof off_line - op, "偏移");
        for (int j = 0; j < dnw && op < sizeof off_line; j++)
            op += (size_t)snprintf(off_line + op, sizeof off_line - op, "%s %ld（0x%lX）",
                                   j ? "," : "", d->w[j].offset, (unsigned long)d->w[j].offset);
        op += (size_t)snprintf(off_line + op, sizeof off_line - op, " ·");
        for (int j = 0; j < dnw && op < sizeof off_line; j++)
            op += (size_t)snprintf(off_line + op, sizeof off_line - op, "%s %s → %s",
                                   j ? " /" : "", d->w[j].orig, d->w[j].applied);
        text_draw(tx, baseline_in(ry + 134, 26, 11), off_line, 11, 0, C_DIM);

        float sw_x = x + w - pad - sw_w;
        float sw_y = ry + 24.0f;
        int hov = !unknown && a->has_mouse &&
                  pt_in((float)a->last_mx, (float)a->last_my, x, ry, w, row_h);
        draw_switch(sw_x, sw_y, sw_w, sw_h, it->state == 1, hov, unknown);

        const char *state_txt;
        uint32_t state_col;
        if (it->state == 1) { state_txt = "已开启"; state_col = C_OK; }
        else if (it->state == 0) { state_txt = "已关闭"; state_col = C_MUTED; }
        else { state_txt = "未知"; state_col = C_WARN; }
        int stw = text_measure(state_txt, 12, 0);
        text_draw(x + w - pad - stw, baseline_in(ry + 66, 26, 12), state_txt, 12, 0, state_col);

        add_hot(a, HOT_DRIVE_SWITCH_BASE + i, x, ry, w, row_h);
        ry += row_h;
    }

    *out_h = h;
}

/* 红绿灯和停车标志页：9 个机器码补丁开关（P07：GUI 4 项 + VAPI 5 项） */
static void draw_tls_control(App *a, float x, float y, float w, float *out_h)
{
    TlsPatches *tp = &a->tls;
    const float pad = 24.0f;
    const float row_h = 172.0f;
    const float group_h = 44.0f;
    const float sw_w = 56.0f, sw_h = 32.0f;
    float inner_w = w - pad * 2;

    char file_name1[128], file_name2[128];
    patch_display_basename(tls_patch_path_for(TLS_PATCH_FILE_GUI), file_name1, sizeof file_name1);
    patch_display_basename(tls_patch_path_for(TLS_PATCH_FILE_VAPI), file_name2, sizeof file_name2);
    char summary[64];
    snprintf(summary, sizeof summary, "已开启 %d / %d", tp->on_n, TLS_PATCH_COUNT);


    int group_n = 1;
    for (int i = 1; i < TLS_PATCH_COUNT; i++)
        if (strcmp(TLS_PATCH_DEFS[i].file, TLS_PATCH_DEFS[i - 1].file) != 0) group_n++;

    int summary_w = text_measure(summary, 12, 0);
    float file_w = inner_w - (float)summary_w - 18.0f;
    if (file_w < 120.0f) file_w = 120.0f;
    float file_h = 52.0f; /* 两行补丁文件名 + 各自状态 */
    float rows_h = TLS_PATCH_COUNT * row_h + group_n * group_h;
    float h = 16 + file_h + 14 + 1 + 8 + rows_h + 16;

    g2_rrect(x, y, w, h, 14, C_EMPTY_BG);
    g2_rrect_line(x, y, w, h, 14, 1.0f, C_EMPTY_LINE);

    float ty = y + 16;
    draw_patch_header_rows(x + pad, ty, file_name1, a->page_file_status[a->page][0],
                           file_name2, a->page_file_status[a->page][1]);
    text_draw(x + w - pad - summary_w, baseline_in(ty, 20, 12), summary, 12, 0,
              tp->unknown_n ? C_WARN : (tp->on_n == TLS_PATCH_COUNT ? C_OK : C_MUTED));

    float div_y = ty + file_h + 14;
    g2_rect(x + pad, div_y, inner_w, 1, C_RULE);
    float ry = div_y + 1 + 8;

    const char *prev_file = NULL;
    for (int i = 0; i < TLS_PATCH_COUNT; i++) {
        const TlsPatchDef *d = &TLS_PATCH_DEFS[i];
        TlsPatchItem *it = &tp->items[i];
        int unknown = (it->state != 0 && it->state != 1);

        if (!prev_file || strcmp(prev_file, d->file) != 0) {
            if (i) g2_rect(x + pad, ry, inner_w, 1, C_RULE);
            int n_in_group = 0;
            for (int k = 0; k < TLS_PATCH_COUNT; k++)
                if (strcmp(TLS_PATCH_DEFS[k].file, d->file) == 0) n_in_group++;
            int is_gui = strcmp(d->file, TLS_PATCH_FILE_GUI) == 0;
            char group_line[240];
            snprintf(group_line, sizeof group_line, "%s 补丁 · %s（%d 项）",
                     is_gui ? "GUI" : "VAPI", d->file, n_in_group);
            g2_rect(x + pad, ry + 10, 4, 24, is_gui ? C_OK : C_WARN);
            text_draw(x + pad + 14.0f, baseline_in(ry + 9, 26, 14), group_line, 14, 1,
                      is_gui ? C_OK : C_WARN);
            ry += group_h;
            prev_file = d->file;
        } else if (i) {
            g2_rect(x + pad, ry, inner_w, 1, C_RULE);
        }

        float pill_w = 48.0f, pill_h = 30.0f;
        float px = x + pad, py = ry + 17.0f;
        g2_rrect(px, py, pill_w, pill_h, 15, C_EMPTY_ICON_BG);
        g2_rrect_line(px, py, pill_w, pill_h, 15, 1.0f, C_EMPTY_ICON_LINE);
        int idw = text_measure(d->id, 13, 1);
        text_draw(px + (pill_w - idw) * 0.5f, baseline_in(py, pill_h, 13), d->id, 13, 1, C_EMPTY_ICON_FG);

        float tx = px + pill_w + 14.0f;
        /* 长函数名单行显示：标题用 15px，避免顶到右侧开关 */
        text_draw(tx, baseline_in(ry + 10, 30, 15), d->title, 15, 1, C_EMPTY_TITLE);
        text_draw(tx, baseline_in(ry + 44, 26, 12), d->func, 12, 0, C_BODY);

        char detail_line[320];
        uint32_t detail_col = C_MUTED;
        if (it->ok) {
            snprintf(detail_line, sizeof detail_line, "%s", d->detail);
        } else if (patch_err_missing(it->err)) {
            snprintf(detail_line, sizeof detail_line, "%s", it->err);
            detail_col = C_WARN;
        } else {
            snprintf(detail_line, sizeof detail_line, "读取失败：%.120s", it->err[0] ? it->err : "未知错误");
            detail_col = C_ERR;
        }
        text_draw(tx, baseline_in(ry + 74, 26, 12), detail_line, 12, 0, detail_col);

        char read_line[160];
        uint32_t read_col;
        if (!it->ok) {
            if (patch_err_missing(it->err)) {
                snprintf(read_line, sizeof read_line, "当前读取：已跳过（补丁文件不存在）");
                read_col = C_WARN;
            } else {
                snprintf(read_line, sizeof read_line, "当前读取：读取失败");
                read_col = C_ERR;
            }
        } else if (it->state == 1) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（补丁值）", it->code);
            read_col = C_OK;
        } else if (it->state == 0) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（原厂值）", it->code);
            read_col = C_BODY;
        } else {
            snprintf(read_line, sizeof read_line, "当前读取：%s（未知值，开关已禁用）", it->code);
            read_col = C_WARN;
        }
        text_draw(tx, baseline_in(ry + 104, 26, 12), read_line, 12, 0, read_col);

        char off_line[260];
        snprintf(off_line, sizeof off_line, "偏移 %ld（0x%lX） · 原厂 %s → 补丁 %s",
                 d->offset, (unsigned long)d->offset, d->orig, d->applied);
        text_draw(tx, baseline_in(ry + 134, 26, 11), off_line, 11, 0, C_DIM);

        float sw_x = x + w - pad - sw_w;
        float sw_y = ry + 24.0f;
        int hov = !unknown && a->has_mouse &&
                  pt_in((float)a->last_mx, (float)a->last_my, x, ry, w, row_h);
        draw_switch(sw_x, sw_y, sw_w, sw_h, it->state == 1, hov, unknown);

        const char *state_txt;
        uint32_t state_col;
        if (it->state == 1) { state_txt = "已开启"; state_col = C_OK; }
        else if (it->state == 0) { state_txt = "已关闭"; state_col = C_MUTED; }
        else { state_txt = "未知"; state_col = C_WARN; }
        int stw = text_measure(state_txt, 12, 0);
        text_draw(x + w - pad - stw, baseline_in(ry + 66, 26, 12), state_txt, 12, 0, state_col);

        add_hot(a, HOT_TLS_SWITCH_BASE + i, x, ry, w, row_h);
        ry += row_h;
    }

    *out_h = h;
}

/* 系统功能页：3 个补丁开关（配置变化后不自动重启 + 远程摄像头访问 + 喷漆车间自定义车膜） */
static void sys_write_counts_text(const SysPatchDef *d, char *out, size_t cap)
{
    int n_utils = 0, n_gui = 0, n_vapi = 0, n_server = 0;
    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > SYS_MAX_WRITES) nw = SYS_MAX_WRITES;
    for (int k = 0; k < nw; k++) {
        const char *f = d->w[k].file;
        if (!f || strcmp(f, SYS_PATCH_FILE_UTILS) == 0) n_utils++;
        else if (strcmp(f, SYS_PATCH_FILE_GUI) == 0) n_gui++;
        else if (strcmp(f, SYS_PATCH_FILE_VAPI) == 0) n_vapi++;
        else if (strcmp(f, SYS_PATCH_FILE_SERVER) == 0) n_server++;
    }
    size_t pos = 0;
    if (out && cap) out[0] = 0;
    if (n_utils && pos < cap)
        pos += (size_t)snprintf(out + pos, cap - pos, "Utils %d", n_utils);
    if (n_gui && pos < cap)
        pos += (size_t)snprintf(out + pos, cap - pos, "%sGUI %d", pos ? " / " : "", n_gui);
    if (n_vapi && pos < cap)
        pos += (size_t)snprintf(out + pos, cap - pos, "%sVAPI %d", pos ? " / " : "", n_vapi);
    if (n_server && pos < cap)
        pos += (size_t)snprintf(out + pos, cap - pos, "%sQtCarServer %d", pos ? " / " : "", n_server);
}

static void draw_sys_control(App *a, float x, float y, float w, float *out_h)
{
    SysPatches *sp = &a->sys;
    const float pad = 24.0f;
    const float row_h = 172.0f;
    const float sw_w = 56.0f, sw_h = 32.0f;
    float inner_w = w - pad * 2;

    const char *sys_file_names[4] = {
        SYS_PATCH_FILE_UTILS,
        SYS_PATCH_FILE_GUI,
        SYS_PATCH_FILE_VAPI,
        SYS_PATCH_FILE_SERVER
    };
    const char *file_names[4];
    char file_bufs[4][128];
    for (int i = 0; i < 4; i++) {
        /* sys_patch_path_for 返回静态缓冲区，必须逐个取完基名再取下一个 */
        patch_display_basename(sys_patch_path_for(sys_file_names[i]),
                               file_bufs[i], sizeof file_bufs[i]);
        file_names[i] = file_bufs[i];
    }
    char summary[64];
    snprintf(summary, sizeof summary, "已开启 %d / %d", sp->on_n, SYS_PATCH_COUNT);

    int summary_w = text_measure(summary, 12, 0);
    float file_h = 26.0f * 4; /* 4 行补丁文件名 + 各自状态 */
    float rows_h = SYS_PATCH_COUNT * row_h;
    float h = 16 + file_h + 14 + 1 + 8 + rows_h + 16;

    g2_rrect(x, y, w, h, 14, C_EMPTY_BG);
    g2_rrect_line(x, y, w, h, 14, 1.0f, C_EMPTY_LINE);

    float ty = y + 16;
    draw_patch_files_rows(x + pad, ty, file_names, a->page_file_status[a->page], 4);
    text_draw(x + w - pad - summary_w, baseline_in(ty, 20, 12), summary, 12, 0,
              sp->unknown_n ? C_WARN : (sp->on_n == SYS_PATCH_COUNT ? C_OK : C_MUTED));

    float div_y = ty + file_h + 14;
    g2_rect(x + pad, div_y, inner_w, 1, C_RULE);
    float ry = div_y + 1 + 8;

    for (int i = 0; i < SYS_PATCH_COUNT; i++) {
        const SysPatchDef *d = &SYS_PATCH_DEFS[i];
        SysPatchItem *it = &sp->items[i];
        int unknown = (it->state != 0 && it->state != 1);

        if (i) g2_rect(x + pad, ry, inner_w, 1, C_RULE);

        float pill_w = 48.0f, pill_h = 30.0f;
        float px = x + pad, py = ry + 17.0f;
        g2_rrect(px, py, pill_w, pill_h, 15, C_EMPTY_ICON_BG);
        g2_rrect_line(px, py, pill_w, pill_h, 15, 1.0f, C_EMPTY_ICON_LINE);
        int idw = text_measure(d->id, 13, 1);
        text_draw(px + (pill_w - idw) * 0.5f, baseline_in(py, pill_h, 13), d->id, 13, 1, C_EMPTY_ICON_FG);

        float tx = px + pill_w + 14.0f;
        text_draw(tx, baseline_in(ry + 10, 30, 15), d->title, 15, 1, C_EMPTY_TITLE);
        text_draw(tx, baseline_in(ry + 44, 26, 12), d->func, 12, 0, C_BODY);

        char detail_line[320];
        uint32_t detail_col = C_MUTED;
        if (it->ok) {
            snprintf(detail_line, sizeof detail_line, "%s", d->detail);
        } else if (patch_err_missing(it->err)) {
            snprintf(detail_line, sizeof detail_line, "%s", it->err);
            detail_col = C_WARN;
        } else {
            snprintf(detail_line, sizeof detail_line, "读取失败：%.120s", it->err[0] ? it->err : "未知错误");
            detail_col = C_ERR;
        }
        text_draw(tx, baseline_in(ry + 74, 26, 12), detail_line, 12, 0, detail_col);

        char read_line[200];
        uint32_t read_col;
        int nw = d->write_n;
        if (nw < 1) nw = 1;
        if (nw > SYS_MAX_WRITES) nw = SYS_MAX_WRITES;
        if (!it->ok) {
            if (patch_err_missing(it->err)) {
                snprintf(read_line, sizeof read_line, "当前读取：已跳过（补丁文件不存在）");
                read_col = C_WARN;
            } else {
                snprintf(read_line, sizeof read_line, "当前读取：读取失败");
                read_col = C_ERR;
            }
        } else if (nw > 1) {
            if (it->state == 1) {
                snprintf(read_line, sizeof read_line, "当前读取：%d 处均为补丁值", nw);
                read_col = C_OK;
            } else if (it->state == 0) {
                snprintf(read_line, sizeof read_line, "当前读取：%d 处均为原厂值", nw);
                read_col = C_BODY;
            } else {
                snprintf(read_line, sizeof read_line,
                         "当前读取：%d 补丁 / %d 原厂 / %d 异常，开关已禁用",
                         it->applied_n, it->orig_n, it->bad_n);
                read_col = C_WARN;
            }
        } else if (it->state == 1) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（补丁值）", it->code);
            read_col = C_OK;
        } else if (it->state == 0) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（原厂值）", it->code);
            read_col = C_BODY;
        } else {
            snprintf(read_line, sizeof read_line, "当前读取：%s（未知值，开关已禁用）", it->code);
            read_col = C_WARN;
        }
        text_draw(tx, baseline_in(ry + 104, 26, 12), read_line, 12, 0, read_col);

        char off_line[260];
        if (nw > 1) {
            char counts[180];
            sys_write_counts_text(d, counts, sizeof counts);
            snprintf(off_line, sizeof off_line, "共 %d 处 · %s", nw, counts);
        } else {
            snprintf(off_line, sizeof off_line, "偏移 %ld（0x%lX）· %s → %s",
                     d->w[0].offset, (unsigned long)d->w[0].offset, d->w[0].orig, d->w[0].applied);
        }
        text_draw(tx, baseline_in(ry + 134, 26, 11), off_line, 11, 0, C_DIM);

        float sw_x = x + w - pad - sw_w;
        float sw_y = ry + 24.0f;
        int hov = !unknown && a->has_mouse &&
                  pt_in((float)a->last_mx, (float)a->last_my, x, ry, w, row_h);
        draw_switch(sw_x, sw_y, sw_w, sw_h, it->state == 1, hov, unknown);

        const char *state_txt;
        uint32_t state_col;
        if (it->state == 1) { state_txt = "已开启"; state_col = C_OK; }
        else if (it->state == 0) { state_txt = "已关闭"; state_col = C_MUTED; }
        else { state_txt = "未知"; state_col = C_WARN; }
        int stw = text_measure(state_txt, 12, 0);
        text_draw(x + w - pad - stw, baseline_in(ry + 66, 26, 12), state_txt, 12, 0, state_col);

        add_hot(a, HOT_SYS_SWITCH_BASE + i, x, ry, w, row_h);
        ry += row_h;
    }

    *out_h = h;
}

/* 首页：patch 目录下各补丁文件的挂载状态 + 手动挂载/覆盖挂载/卸载 */
/* 行车播放页：3 个机器码补丁开关（01 剧场/视频/游戏放行 + 02 车鱼 + 03 行驶中允许游戏） */
static void draw_theater_control(App *a, float x, float y, float w, float *out_h)
{
    TheaterPatches *tp = &a->theater;
    const float pad = 24.0f;
    const float row_h = 172.0f;
    const float sw_w = 56.0f, sw_h = 32.0f;
    float inner_w = w - pad * 2;

    char file_name1[128], file_name2[128];
    patch_display_basename(theater_patch_path_for(THEATER_PATCH_FILE_NAME), file_name1, sizeof file_name1);
    patch_display_basename(theater_patch_path_for(THEATER_PATCH_FILE_CHROMIUM), file_name2, sizeof file_name2);
    char summary[64];
    snprintf(summary, sizeof summary, "已开启 %d / %d", tp->on_n, THEATER_PATCH_COUNT);


    int summary_w = text_measure(summary, 12, 0);
    float file_w = inner_w - (float)summary_w - 18.0f;
    if (file_w < 120.0f) file_w = 120.0f;
    float file_h = 52.0f; /* 两行补丁文件名 + 各自状态 */
    float rows_h = THEATER_PATCH_COUNT * row_h;
    float h = 16 + file_h + 14 + 1 + 8 + rows_h + 16;

    g2_rrect(x, y, w, h, 14, C_EMPTY_BG);
    g2_rrect_line(x, y, w, h, 14, 1.0f, C_EMPTY_LINE);

    float ty = y + 16;
    draw_patch_header_rows(x + pad, ty, file_name1, a->page_file_status[a->page][0],
                           file_name2, a->page_file_status[a->page][1]);
    text_draw(x + w - pad - summary_w, baseline_in(ty, 20, 12), summary, 12, 0,
              tp->unknown_n ? C_WARN : (tp->on_n == THEATER_PATCH_COUNT ? C_OK : C_MUTED));

    float div_y = ty + file_h + 14;
    g2_rect(x + pad, div_y, inner_w, 1, C_RULE);
    float ry = div_y + 1 + 8;

    for (int i = 0; i < THEATER_PATCH_COUNT; i++) {
        const TheaterPatchDef *d = &THEATER_PATCH_DEFS[i];
        TheaterPatchItem *it = &tp->items[i];
        int unknown = (it->state != 0 && it->state != 1);
        int nw = d->write_n;
        if (nw < 1) nw = 1;
        if (nw > THEATER_MAX_WRITES) nw = THEATER_MAX_WRITES;

        if (i) g2_rect(x + pad, ry, inner_w, 1, C_RULE);

        float pill_w = 48.0f, pill_h = 30.0f;
        float px = x + pad, py = ry + 17.0f;
        g2_rrect(px, py, pill_w, pill_h, 15, C_EMPTY_ICON_BG);
        g2_rrect_line(px, py, pill_w, pill_h, 15, 1.0f, C_EMPTY_ICON_LINE);
        int idw = text_measure(d->id, 13, 1);
        text_draw(px + (pill_w - idw) * 0.5f, baseline_in(py, pill_h, 13), d->id, 13, 1, C_EMPTY_ICON_FG);

        float tx = px + pill_w + 14.0f;
        /* 长函数名单行显示：标题用 15px，避免顶到右侧开关 */
        text_draw(tx, baseline_in(ry + 10, 30, 15), d->title, 15, 1, C_EMPTY_TITLE);
        text_draw(tx, baseline_in(ry + 44, 26, 12), d->func, 12, 0, C_BODY);

        char detail_line[320];
        uint32_t detail_col = C_MUTED;
        if (it->ok) {
            snprintf(detail_line, sizeof detail_line, "%s", d->detail);
        } else if (patch_err_missing(it->err)) {
            snprintf(detail_line, sizeof detail_line, "%s", it->err);
            detail_col = C_WARN;
        } else {
            snprintf(detail_line, sizeof detail_line, "读取失败：%.120s", it->err[0] ? it->err : "未知错误");
            detail_col = C_ERR;
        }
        text_draw(tx, baseline_in(ry + 74, 26, 12), detail_line, 12, 0, detail_col);

        char read_line[160];
        uint32_t read_col;
        if (!it->ok) {
            if (patch_err_missing(it->err)) {
                snprintf(read_line, sizeof read_line, "当前读取：已跳过（补丁文件不存在）");
                read_col = C_WARN;
            } else {
                snprintf(read_line, sizeof read_line, "当前读取：读取失败");
                read_col = C_ERR;
            }
        } else if (nw > 1) {
            if (it->state == 1) {
                snprintf(read_line, sizeof read_line, "当前读取：%d 处均为补丁值", nw);
                read_col = C_OK;
            } else if (it->state == 0) {
                snprintf(read_line, sizeof read_line, "当前读取：%d 处均为原厂值", nw);
                read_col = C_BODY;
            } else {
                snprintf(read_line, sizeof read_line, "当前读取：%d 处值不一致，开关已禁用", nw);
                read_col = C_WARN;
            }
        } else if (it->state == 1) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（补丁值）", it->code);
            read_col = C_OK;
        } else if (it->state == 0) {
            snprintf(read_line, sizeof read_line, "当前读取：%s（原厂值）", it->code);
            read_col = C_BODY;
        } else {
            snprintf(read_line, sizeof read_line, "当前读取：%.60s（未知值，开关已禁用）", it->code);
            read_col = C_WARN;
        }
        text_draw(tx, baseline_in(ry + 104, 26, 12), read_line, 12, 0, read_col);

        char off_line[260];
        if (nw == 1) {
            snprintf(off_line, sizeof off_line, "偏移 %ld（0x%lX）· %s → %s",
                     d->w[0].offset, (unsigned long)d->w[0].offset, d->w[0].orig, d->w[0].applied);
        } else if (nw == 2) {
            snprintf(off_line, sizeof off_line, "偏移 %ld / %ld（2 处）",
                     d->w[0].offset, d->w[1].offset);
        } else {
            snprintf(off_line, sizeof off_line, "偏移 %ld / … / %ld（共 %d 处）",
                     d->w[0].offset, d->w[nw - 1].offset, nw);
        }
        text_draw(tx, baseline_in(ry + 134, 26, 11), off_line, 11, 0, C_DIM);

        float sw_x = x + w - pad - sw_w;
        float sw_y = ry + 24.0f;
        int hov = !unknown && a->has_mouse &&
                  pt_in((float)a->last_mx, (float)a->last_my, x, ry, w, row_h);
        draw_switch(sw_x, sw_y, sw_w, sw_h, it->state == 1, hov, unknown);

        const char *state_txt;
        uint32_t state_col;
        if (it->state == 1) { state_txt = "已开启"; state_col = C_OK; }
        else if (it->state == 0) { state_txt = "已关闭"; state_col = C_MUTED; }
        else { state_txt = "未知"; state_col = C_WARN; }
        int stw = text_measure(state_txt, 12, 0);
        text_draw(x + w - pad - stw, baseline_in(ry + 66, 26, 12), state_txt, 12, 0, state_col);

        add_hot(a, HOT_THEATER_SWITCH_BASE + i, x, ry, w, row_h);
        ry += row_h;
    }

    *out_h = h;
}

/* 首页：patch 目录下各补丁文件的挂载状态 + 手动挂载/覆盖挂载/卸载 */
static void draw_home_control(App *a, float x, float y, float w, float *out_h)
{
    PatchMounts *pm = &a->mounts;
    const float pad = 24.0f;
    float inner_w = w - pad * 2;

    float rowh[PATCH_MOUNT_MAX];
    for (int i = 0; i < PATCH_MOUNT_MAX; i++) rowh[i] = 0;

    char dir_line[640];
    snprintf(dir_line, sizeof dir_line, "补丁目录：%s", pm->dir);
    char summary[128];
    if (pm->dir_ok) {
        if (pm->other_n > 0)
            snprintf(summary, sizeof summary, "本目录生效 %d/%d · 其它来源 %d",
                     pm->mounted_n, pm->n, pm->other_n);
        else
            snprintf(summary, sizeof summary, "已挂载 %d / 共 %d 个", pm->mounted_n, pm->n);
    } else {
        snprintf(summary, sizeof summary, "目录不可用");
    }
    uint32_t scol = !pm->dir_ok ? C_ERR
                    : (pm->n > 0 && pm->mounted_n == pm->n && pm->other_n == 0 ? C_OK : C_WARN);

    const char *hint = "每行显示补丁文件 SHA256，并与固件 2026.26.300.12 原厂基准对比标注（一致 / 已修改）。\n"
                       "「挂载」bind 到系统路径，「卸载」移除全部挂载层并恢复原厂文件，重启 QtCar 后生效；" 
                       "其它来源挂载可点「覆盖挂载」：先移除其它来源，再挂载本目录补丁。\n"
                       "「删除挂载文件」会先取消目标上的挂载（恢复原厂文件），再删除 patch 目录里的补丁文件。";

    int all_mounted = pm->dir_ok && pm->n > 0 && pm->mounted_n == pm->n && pm->other_n == 0;
    const char *mount_all_label = all_mounted ? "卸载全部" : "挂载全部";
    int mount_all_tw = text_measure(mount_all_label, 13, 0);
    float mount_all_w = (float)mount_all_tw + 36.0f;
    const float mount_all_h = 32.0f;
    int summary_w = text_measure(summary, 12, 0);
    float dir_w = inner_w - (float)summary_w - mount_all_w - 30.0f;
    if (dir_w < 120.0f) dir_w = 120.0f;
    float dir_h = text_block_height(dir_w, 20, dir_line, 12, 0);
    if (dir_h < 26.0f) dir_h = 26.0f;
    if (dir_h < mount_all_h) dir_h = mount_all_h;
    float lists_h;
    if (!pm->dir_ok) lists_h = text_block_height(inner_w, 20, pm->err, 12, 0) + 8;
    else if (pm->n == 0) lists_h = 56.0f;
    else {
        lists_h = 0;
        for (int i = 0; i < pm->n; i++) {
            if (pm->items[i].mount_state == PATCH_MOUNT_OTHER) {
                char sline[640];
                snprintf(sline, sizeof sline, "来源：%s",
                         pm->items[i].mount_source[0] ? pm->items[i].mount_source : "未知来源");
                float sh = text_block_height(inner_w, 20, sline, 12, 0);
                rowh[i] = 154.0f + sh + 14.0f;
                if (rowh[i] < 196.0f) rowh[i] = 196.0f;
            } else {
                rowh[i] = 168.0f;
            }
            lists_h += rowh[i];
        }
    }
    float hint_h = text_block_height(inner_w, 20, hint, 12, 0);

    const char *copy_label = "一键复制到patch目录";
    char missing_title[64];
    missing_title[0] = 0;
    float copy_btn_w = 0.0f, copy_h = 0.0f;
    if (pm->missing_n > 0) {
        snprintf(missing_title, sizeof missing_title, "缺少需要的挂载文件（%d）", pm->missing_n);
        copy_btn_w = (float)text_measure(copy_label, 15, 0) + 48.0f;
        /* 标题+按钮一行 52，下面每个缺失文件单独一行 56，底部留 8 */
        copy_h = 58.0f + 56.0f * (float)pm->missing_n + 8.0f;
    }

    float h = 16 + dir_h + 14 + 1 + 8 + copy_h + lists_h + 14 + hint_h + 16;

    g2_rrect(x, y, w, h, 14, C_EMPTY_BG);
    g2_rrect_line(x, y, w, h, 14, 1.0f, C_EMPTY_LINE);

    float ty = y + 16;
    text_draw_block(x + pad, ty, dir_w, 20, dir_line, 12, 0, C_MUTED, 0);
    float mabx = x + w - pad - mount_all_w;
    float maby = ty - 2.0f;
    text_draw(mabx - 16.0f - (float)summary_w, baseline_in(ty, 20, 12), summary, 12, 0, scol);
    int mapressed = a->mouse_down && a->pressed_id == HOT_HOME_MOUNT_ALL;
    int mahov = a->has_mouse && pt_in((float)a->last_mx, (float)a->last_my,
                                      mabx, maby, mount_all_w, mount_all_h);
    uint32_t mabg = mapressed ? C_ACCENT_PRESS : (mahov ? C_ACCENT_HOVER : C_ACCENT);
    g2_rrect(mabx, maby, mount_all_w, mount_all_h, 10, mabg);
    if (mapressed) g2_rrect_line(mabx, maby, mount_all_w, mount_all_h, 10, 2.0f, 0x7FA0F4FFu);
    text_draw(mabx + (mount_all_w - (float)mount_all_tw) * 0.5f,
              baseline_in(maby, mount_all_h, 13) + (mapressed ? 1.5f : 0.0f),
              mount_all_label, 13, 0, C_WHITE);
    add_hot(a, HOT_HOME_MOUNT_ALL, mabx, maby, mount_all_w, mount_all_h);

    ty += dir_h + 14;
    g2_rect(x + pad, ty, inner_w, 1, C_RULE);
    ty += 1 + 8;

    if (pm->missing_n > 0) {
        float mty = ty;
        text_draw(x + pad, baseline_in(mty, 52.0f, 15), missing_title, 15, 1, C_WARN);
        float cbx = x + w - pad - copy_btn_w;
        int cpressed = a->mouse_down && a->pressed_id == HOT_HOME_COPY;
        int chov = a->has_mouse && pt_in((float)a->last_mx, (float)a->last_my, cbx, mty, copy_btn_w, 52.0f);
        uint32_t bgc = cpressed ? C_ACCENT_PRESS : (chov ? C_ACCENT_HOVER : C_ACCENT);
        g2_rrect(cbx, mty, copy_btn_w, 52.0f, 12, bgc);
        if (cpressed) g2_rrect_line(cbx, mty, copy_btn_w, 52.0f, 12, 2.0f, 0x7FA0F4FFu);
        text_draw(cbx + 24.0f, baseline_in(mty, 52.0f, 15) + (cpressed ? 1.5f : 0.0f),
                  copy_label, 15, 1, C_WHITE);
        add_hot(a, HOT_HOME_COPY, cbx, mty, copy_btn_w, 52.0f);

        const float row_r = x + w - pad;
        int bw = text_measure("缺失", 13, 0) + 30;
        float bx = row_r - bw;
        float ry = mty + 58.0f;
        for (int i = 0; i < pm->missing_n; i++) {
            PatchMissing *m = &pm->missing[i];
            if (i) g2_rect(x + pad, ry, inner_w, 1, C_RULE);
            g2_rrect(bx, ry + 10.0f, (float)bw, 36, 18, 0xE5534B1Fu);
            g2_rrect_line(bx, ry + 10.0f, (float)bw, 36, 18, 1.0f, 0xE5534B66u);
            text_draw(bx + 15.0f, baseline_in(ry + 10.0f, 36, 13), "缺失", 13, 0, C_ERR);
            float tw = inner_w - (float)bw - 22.0f;
            if (tw < 120.0f) tw = 120.0f;
            text_draw(x + pad, baseline_in(ry + 4.0f, 24, 15), m->name, 15, 1, C_EMPTY_TITLE);
            char sline[640];
            snprintf(sline, sizeof sline, "→ %s%s", m->source,
                     m->source_ok ? "" : "（系统文件不存在）");
            text_draw_block(x + pad, ry + 32.0f, tw, 20, sline, 12, 0,
                            m->source_ok ? C_DIM : C_ERR, 0);
            ry += 56.0f;
        }
        ty += copy_h;
    }

    if (!pm->dir_ok) {
        text_draw_block(x + pad, ty, inner_w, 20, pm->err, 12, 0, C_ERR, 0);
    } else if (pm->n == 0) {
        text_draw(x + pad, baseline_in(ty, 32, 13), "patch 目录里没有可显示的补丁文件", 13, 0, C_MUTED);
    } else {
        const float row_r = x + w - pad;
        float ry = ty;
        for (int i = 0; i < pm->n; i++) {
            PatchEntry *e = &pm->items[i];
            if (i || pm->missing_n > 0) g2_rect(x + pad, ry, inner_w, 1, C_RULE);

            const char *badge;
            uint32_t bg, line, fg;
            if (e->mount_state == PATCH_MOUNT_SELF) {
                badge = "已挂载"; bg = 0x2FB67C26u; line = 0x2FB67C66u; fg = C_OK;
            } else if (e->mount_state == PATCH_MOUNT_OTHER) {
                badge = "其它来源"; bg = 0x3E6AE126u; line = 0x3E6AE166u; fg = 0x8FB0FFu;
            } else if (e->target_ok) {
                badge = "未挂载"; bg = 0xE8A33D1Fu; line = 0xE8A33D66u; fg = C_WARN;
            } else {
                badge = "目标不存在"; bg = 0xE5534B1Fu; line = 0xE5534B66u; fg = C_ERR;
            }
            int bw = text_measure(badge, 13, 0) + 30;
            float bx = row_r - bw;
            float by = ry + 21.0f;
            g2_rrect(bx, by, (float)bw, 36, 18, bg);
            g2_rrect_line(bx, by, (float)bw, 36, 18, 1.0f, line);
            text_draw(bx + 15, baseline_in(by, 36, 13), badge, 13, 0, fg);

            float left_btn = bx - 14.0f;
            if (e->target_ok) {
                float btn_right = left_btn;
                if (e->mount_state == PATCH_MOUNT_OTHER) {
                    /* 最右：灰色「卸载」——卸载当前其它来源挂载 */
                    const char *ul = "卸载";
                    int h_uid = HOT_HOME_UNMOUNT_BASE + i;
                    int upressed = a->mouse_down && a->pressed_id == h_uid;
                    int ulw = text_measure(ul, 15, 0);
                    float uw = (float)ulw + 44.0f, uh = 52.0f;
                    float ux = btn_right - uw;
                    float uy = ry + 13.0f;
                    float udy = upressed ? 1.5f : 0.0f;
                    int hov = a->has_mouse && pt_in((float)a->last_mx, (float)a->last_my, ux, uy, uw, uh);
                    g2_rrect(ux, uy, uw, uh, 12, upressed ? C_ACTION_PRESS_BG : (hov ? C_ACTION_HOVER_BG : C_ACTION_BG));
                    g2_rrect_line(ux, uy, uw, uh, 12, upressed ? 2.0f : 1.0f,
                                  upressed ? C_ACTION_PRESS_LINE : (hov ? C_ACTION_HOVER_LINE : C_ACTION_LINE));
                    text_draw(ux + 22.0f, baseline_in(uy, uh, 15) + udy, ul, 15, 0, C_ACTION_FG);
                    add_hot(a, h_uid, ux, uy, uw, uh);
                    left_btn = ux;

                    /* 左侧：蓝色「覆盖挂载」——把本目录补丁叠到它上方 */
                    const char *ml = "覆盖挂载";
                    int h_mid = HOT_HOME_ACTION_BASE + i;
                    int mpressed = a->mouse_down && a->pressed_id == h_mid;
                    int mlw = text_measure(ml, 15, 0);
                    float mw = (float)mlw + 48.0f, mh = 52.0f;
                    float mx = ux - 12.0f - mw;
                    float my = ry + 13.0f;
                    float mdy = mpressed ? 1.5f : 0.0f;
                    int mhov = a->has_mouse && pt_in((float)a->last_mx, (float)a->last_my, mx, my, mw, mh);
                    uint32_t bgc = mpressed ? C_ACCENT_PRESS : (mhov ? C_ACCENT_HOVER : C_ACCENT);
                    g2_rrect(mx, my, mw, mh, 12, bgc);
                    if (mpressed) g2_rrect_line(mx, my, mw, mh, 12, 2.0f, 0x7FA0F4FFu);
                    text_draw(mx + 24.0f, baseline_in(my, mh, 15) + mdy, ml, 15, 1, C_WHITE);
                    add_hot(a, h_mid, mx, my, mw, mh);
                    left_btn = mx;
                } else {
                    const char *label = e->mount_state == PATCH_MOUNT_SELF ? "卸载" : "挂载";
                    int h_id = HOT_HOME_ACTION_BASE + i;
                    int pressed = a->mouse_down && a->pressed_id == h_id;
                    int lw = text_measure(label, 15, 0);
                    float mbw = (float)lw + 44.0f, mbh = 52.0f;
                    float mbx = btn_right - mbw;
                    float mby = ry + 13.0f;
                    float mdy = pressed ? 1.5f : 0.0f;
                    int hov = a->has_mouse && pt_in((float)a->last_mx, (float)a->last_my, mbx, mby, mbw, mbh);
                    if (e->mount_state == PATCH_MOUNT_SELF) {
                        g2_rrect(mbx, mby, mbw, mbh, 12, pressed ? C_ACTION_PRESS_BG : (hov ? C_ACTION_HOVER_BG : C_ACTION_BG));
                        g2_rrect_line(mbx, mby, mbw, mbh, 12, pressed ? 2.0f : 1.0f,
                                      pressed ? C_ACTION_PRESS_LINE : (hov ? C_ACTION_HOVER_LINE : C_ACTION_LINE));
                        text_draw(mbx + 22.0f, baseline_in(mby, mbh, 15) + mdy, label, 15, 0, C_ACTION_FG);
                    } else {
                        uint32_t bgc = pressed ? C_ACCENT_PRESS : (hov ? C_ACCENT_HOVER : C_ACCENT);
                        g2_rrect(mbx, mby, mbw, mbh, 12, bgc);
                        if (pressed) g2_rrect_line(mbx, mby, mbw, mbh, 12, 2.0f, 0x7FA0F4FFu);
                        text_draw(mbx + 24.0f, baseline_in(mby, mbh, 15) + mdy, label, 15, 1, C_WHITE);
                    }
                    add_hot(a, h_id, mbx, mby, mbw, mbh);
                    left_btn = mbx;
                }
            }

            /* 挂载操作按钮左侧：红色「删除挂载文件」——已挂载时先取消挂载再删除补丁文件 */
            {
                const char *dl = "删除挂载文件";
                int h_did = HOT_HOME_DELETE_BASE + i;
                int dpressed = a->mouse_down && a->pressed_id == h_did;
                int dlw = text_measure(dl, 15, 0);
                float dw = (float)dlw + 44.0f, dh = 52.0f;
                float dx = left_btn - 12.0f - dw;
                float dy = ry + 13.0f;
                float ddy = dpressed ? 1.5f : 0.0f;
                int dhov = a->has_mouse && pt_in((float)a->last_mx, (float)a->last_my, dx, dy, dw, dh);
                uint32_t dbg = dpressed ? 0xE5534B3Fu : (dhov ? 0xE5534B2Cu : 0xE5534B1Fu);
                g2_rrect(dx, dy, dw, dh, 12, dbg);
                g2_rrect_line(dx, dy, dw, dh, 12, dpressed ? 2.0f : 1.0f,
                              dpressed ? 0xE5534B99u : (dhov ? 0xE5534B80u : 0xE5534B55u));
                text_draw(dx + 22.0f, baseline_in(dy, dh, 15) + ddy, dl, 15, 0, C_ERR);
                add_hot(a, h_did, dx, dy, dw, dh);
                left_btn = dx;
            }

            float right_reserved = (row_r - left_btn) + 16.0f;
            float tw_max = inner_w - right_reserved - 16.0f;
            char num_txt[16];
            snprintf(num_txt, sizeof num_txt, "%02d", i + 1);
            float num_w = 40.0f, num_h = 28.0f;
            float nx = x + pad, ny = ry + 10.0f;
            g2_rrect(nx, ny, num_w, num_h, 8.0f, C_ACCENT);
            int num_tw = text_measure(num_txt, 13, 1);
            text_draw(nx + (num_w - (float)num_tw) * 0.5f, baseline_in(ny, num_h, 13),
                      num_txt, 13, 1, C_WHITE);
            text_draw(nx + num_w + 12.0f, baseline_in(ry + 14, 24, 15), e->file, 15, 1, C_EMPTY_TITLE);
            char tline[640];
            snprintf(tline, sizeof tline, "→ %s", e->target);
            text_draw_block(x + pad, ry + 42, tw_max, 20, tline, 12, 0,
                            e->target_ok ? C_DIM : C_ERR, 0);

            char hline[256];
            snprintf(hline, sizeof hline, "文件SHA256：%s",
                     e->sha_ok ? e->sha256 : "计算失败");
            text_draw_block(x + pad, ry + 70, inner_w, 20, hline, 12, 0,
                            e->sha_ok ? C_BODY : C_ERR, 0);

            char fline[256];
            if (e->factory_known)
                snprintf(fline, sizeof fline, "原厂SHA256：%s", e->factory_sha256);
            else
                snprintf(fline, sizeof fline, "原厂SHA256：未内置该文件基准");
            text_draw_block(x + pad, ry + 98, inner_w, 20, fline, 12, 0,
                            e->factory_known ? C_MUTED : C_DIM, 0);

            const char *cmp_txt;
            uint32_t cmp_col;
            if (!e->sha_ok) {
                cmp_txt = "对比结果：无法计算（补丁文件读取失败）"; cmp_col = C_ERR;
            } else if (!e->factory_known) {
                cmp_txt = "对比结果：未知（无原厂基准）"; cmp_col = C_MUTED;
            } else if (e->sha_match == 1) {
                cmp_txt = "对比结果：与原厂一致"; cmp_col = C_OK;
            } else {
                cmp_txt = "对比结果：已修改（SHA256 与原厂不同）"; cmp_col = C_WARN;
            }
            text_draw_block(x + pad, ry + 126, inner_w, 20, cmp_txt, 12, 1, cmp_col, 0);

            if (e->mount_state == PATCH_MOUNT_OTHER) {
                char sline[640];
                snprintf(sline, sizeof sline, "来源：%s",
                         e->mount_source[0] ? e->mount_source : "未知来源");
                text_draw_block(x + pad, ry + 154, inner_w, 20, sline, 12, 0, C_WARN, 0);
            }
            ry += rowh[i];
        }
    }

    float hy = ty + lists_h + 14;
    text_draw_block(x + pad, hy, inner_w, 20, hint, 12, 0, C_MUTED, 0);

    *out_h = h;
}

static void draw_about_control(App *a, float x, float y, float w, float *out_h)
{
    const float pad = 24.0f;
    const float gap = 16.0f;
    const float inner_w = w - pad * 2.0f;
    float cy = y;

    /* 品牌介绍 */
    const char *desc =
        "Patch管理器是面向特斯拉 MCU（AMD，固件 2026.26.300.12）的原生补丁管理工具。"
        "界面直接通过 X11 + EGL/OpenGL ES 2.0 + FreeType 自绘，不依赖 Chromium 或 HTML，启动快、占用低。\n"
        "常用补丁的机器码写入、原厂回读校验、补丁文件挂载与服务重启都集中在这里；"
        "所有开关在写入前都会检查原厂字节，遇到未知机器码自动禁用，避免误改。";
    char sub[160];
    snprintf(sub, sizeof sub, "v%s  ·  作者：悦哥  ·  Tesla MCU（AMD）原生车机工具", PM_VERSION);
    float desc_h = text_block_height(inner_w, 25.0f, desc, 14, 0);
    float c1_h = 22.0f + 48.0f + 18.0f + desc_h + 22.0f;
    g2_rrect(x, cy, w, c1_h, 14, C_EMPTY_BG);
    g2_rrect_line(x, cy, w, c1_h, 14, 1.0f, C_EMPTY_LINE);
    g2_rrect(x + pad, cy + 22.0f, 48.0f, 48.0f, 12, C_ACCENT);
    icon_about(x + pad + 24.0f, cy + 22.0f + 24.0f, 27.0f, C_WHITE);
    text_draw(x + pad + 64.0f, baseline_in(cy + 19.0f, 27.0f, 20), "Patch管理器", 20, 1, C_TITLE);
    text_draw(x + pad + 64.0f, baseline_in(cy + 47.0f, 21.0f, 12), sub, 12, 0, C_MUTED);
    text_draw_block(x + pad, cy + 22.0f + 48.0f + 18.0f, inner_w, 25.0f, desc, 14, 0, C_BODY, 0);
    cy += c1_h + gap;

    /* 软件信息 */
    const char *info_labels[6] = {
        "软件版本", "作者", "适用固件", "界面渲染", "补丁目录", "日志路径"
    };
    char ver[32];
    snprintf(ver, sizeof ver, "v%s", PM_VERSION);
    const char *info_vals[6] = {
        ver,
        "悦哥",
        "Tesla 2026.26.300.12 · MCU（AMD）",
        "原生 X11 · EGL · GLES2 · FreeType",
        PATCH_DIR_DEFAULT,
        "/run/wany/patchmanager/log"
    };
    float col_gap = 24.0f;
    float col_w = (inner_w - col_gap) * 0.5f;
    const float info_row_h = 62.0f;
    float c2_h = 20.0f + 24.0f + 12.0f + 3.0f * info_row_h + 12.0f;
    g2_rrect(x, cy, w, c2_h, 14, C_EMPTY_BG);
    g2_rrect_line(x, cy, w, c2_h, 14, 1.0f, C_EMPTY_LINE);
    text_draw(x + pad, baseline_in(cy + 20.0f, 24.0f, 16), "软件信息", 16, 1, C_EMPTY_TITLE);
    float gy = cy + 20.0f + 24.0f + 12.0f;
    for (int i = 0; i < 6; i++) {
        int r = i / 2;
        int c = i % 2;
        float gx = x + pad + c * (col_w + col_gap);
        float ty = gy + r * info_row_h;
        text_draw(gx, baseline_in(ty, 19.0f, 12), info_labels[i], 12, 0, C_SECTION);
        text_draw(gx, baseline_in(ty + 22.0f, 24.0f, 14), info_vals[i], 14, 0, C_BODY);
    }
    cy += c2_h + gap;

    /* 在线更新 */
    {
        const float upd_h = 108.0f;
        g2_rrect(x, cy, w, upd_h, 14, C_EMPTY_BG);
        g2_rrect_line(x, cy, w, upd_h, 14, 1.0f, C_EMPTY_LINE);
        text_draw(x + pad, baseline_in(cy + 16.0f, 24.0f, 16), "在线更新", 16, 1, C_EMPTY_TITLE);
        char cur[64];
        snprintf(cur, sizeof cur, "当前版本 v%s", PM_VERSION);
        int curw = text_measure(cur, 12, 0);
        text_draw(x + w - pad - curw, baseline_in(cy + 18.0f, 22.0f, 12), cur, 12, 0, C_MUTED);

        const char *phase = a->update_phase;
        const char *status;
        uint32_t scol = C_BODY;
        if (!phase[0]) {
            status = "尚未检查更新";
            scol = C_MUTED;
        } else if (!strcmp(phase, "checking")) {
            status = a->update_msg[0] ? a->update_msg : "正在检查更新…";
            scol = C_BODY;
        } else if (!strcmp(phase, "available")) {
            status = a->update_msg[0] ? a->update_msg : "发现新版本";
            scol = C_WARN;
        } else if (!strcmp(phase, "uptodate")) {
            status = a->update_msg[0] ? a->update_msg : "已是最新版本";
            scol = C_OK;
        } else if (!strcmp(phase, "downloading") || !strcmp(phase, "installing") || !strcmp(phase, "restarting")) {
            status = a->update_msg[0] ? a->update_msg : "正在更新…";
            scol = C_BODY;
        } else if (!strcmp(phase, "done")) {
            status = a->update_msg[0] ? a->update_msg : "更新完成";
            scol = C_OK;
        } else {
            status = a->update_msg[0] ? a->update_msg : "更新失败";
            scol = C_ERR;
        }

        float btn_w = 116.0f, btn_h = 40.0f;
        float check_x = x + w - pad - btn_w;
        int available = !strcmp(phase, "available");
        text_draw(x + pad, baseline_in(cy + 42.0f, 24.0f, 14), status, 14, 0, scol);

        const char *sub = "";
        if (a->update_notes[0] && available) sub = a->update_notes;
        else if (available) sub = "GitHub Release · 安装前自动校验 SHA256";
        else if (!phase[0] || !strcmp(phase, "uptodate")) sub = "更新源：GitHub · 自动校验 SHA256";
        else if (!strcmp(phase, "error")) sub = "请检查车机网络后重试";
        else if (!strcmp(phase, "checking") || !strcmp(phase, "downloading") ||
                 !strcmp(phase, "installing") || !strcmp(phase, "restarting")) sub = "请在更新完成前不要关闭页面";
        if (sub[0]) text_draw(x + pad, baseline_in(cy + 68.0f, 22.0f, 12), sub, 12, 0, C_MUTED);

        int disabled = a->update_busy || !strcmp(phase, "checking") ||
                       !strcmp(phase, "downloading") || !strcmp(phase, "installing") ||
                       !strcmp(phase, "restarting");
        if (available && !disabled) {
            draw_update_action_button(a, check_x - btn_w - 10.0f, cy + 36.0f, btn_w, btn_h,
                                      HOT_UPDATE_APPLY, "立即更新", 1, 0);
        }
        draw_update_action_button(a, check_x, cy + 36.0f, btn_w, btn_h,
                                  HOT_UPDATE_CHECK, "检查更新", 0, disabled);
        cy += upd_h + gap;
    }

    /* 卸载 Patch管理器 */
    {
        const float btn_w = 132.0f, btn_h = 40.0f;
        int is_car = !strcmp(a->home_dir, "/var/wany/patchmanager");
        char un_script[820];
        snprintf(un_script, sizeof un_script, "%s/scripts/uninstall.sh", a->home_dir);
        int can_uninstall = is_car && access(un_script, R_OK) == 0;
        int busy = a->uninstall_busy || a->update_busy;

        if (a->uninstall_busy) {
            const float un_h = 108.0f;
            g2_rrect(x, cy, w, un_h, 14, C_EMPTY_BG);
            g2_rrect_line(x, cy, w, un_h, 14, 1.0f, C_EMPTY_LINE);
            text_draw(x + pad, baseline_in(cy + 18.0f, 24.0f, 16), "正在卸载 Patch管理器", 16, 1, C_EMPTY_TITLE);
            text_draw_block(x + pad, cy + 20.0f + 24.0f + 10.0f, inner_w, 22.0f,
                            "正在恢复原厂文件并移除程序，QtCar 即将重启，请稍候…", 13, 0, C_MUTED, 0);
            cy += un_h + gap;
        } else if (a->uninstall_confirm && can_uninstall) {
            const char *warn =
                "确认卸载？将停止 Patch管理器、取消全部补丁挂载并恢复原厂文件，删除安装目录和启动器图标，"
                "随后自动重启 QtCar（屏幕黑约 10 秒）。建议在 P 挡停车时操作。";
            float warn_h = text_block_height(inner_w, 22.0f, warn, 13, 0);
            float un_h = 20.0f + 24.0f + 10.0f + warn_h + 18.0f + btn_h + 20.0f;
            g2_rrect(x, cy, w, un_h, 14, C_EMPTY_BG);
            g2_rrect_line(x, cy, w, un_h, 14, 1.0f, C_ERR);
            text_draw(x + pad, baseline_in(cy + 20.0f, 24.0f, 16), "确认卸载 Patch管理器？", 16, 1, C_TITLE);
            text_draw_block(x + pad, cy + 20.0f + 24.0f + 10.0f, inner_w, 22.0f, warn, 13, 0, C_BODY, 0);
            float bx = x + w - pad - btn_w;
            float by = cy + un_h - 20.0f - btn_h;
            draw_danger_action_button(a, bx, by, btn_w, btn_h, HOT_UNINSTALL_CONFIRM, "确认卸载", busy);
            draw_update_action_button(a, bx - 10.0f - 108.0f, by, 108.0f, btn_h,
                                      HOT_UNINSTALL_CANCEL, "取消", 0, 0);
            cy += un_h + gap;
        } else {
            const char *udesc =
                "停止程序并恢复全部原厂文件，移除启动器图标并删除 /var/wany/patchmanager 安装目录，卸载后自动重启 QtCar。";
            float desc_w = inner_w - btn_w - 24.0f;
            if (desc_w < 220.0f) desc_w = 220.0f;
            float udesc_h = text_block_height(desc_w, 22.0f, udesc, 13, 0);
            float un_h = 20.0f + 24.0f + 10.0f + udesc_h + 20.0f;
            if (un_h < 108.0f) un_h = 108.0f;
            g2_rrect(x, cy, w, un_h, 14, C_EMPTY_BG);
            g2_rrect_line(x, cy, w, un_h, 14, 1.0f, C_EMPTY_LINE);
            text_draw(x + pad, baseline_in(cy + 20.0f, 24.0f, 16), "卸载 Patch管理器", 16, 1, C_EMPTY_TITLE);
            text_draw_block(x + pad, cy + 20.0f + 24.0f + 10.0f, desc_w, 22.0f, udesc, 13, 0, C_MUTED, 0);
            float bx = x + w - pad - btn_w;
            float by = cy + (un_h - btn_h) * 0.5f;
            const char *label = can_uninstall ? "卸载" : "仅车机可用";
            draw_danger_action_button(a, bx, by, btn_w, btn_h, HOT_UNINSTALL, label, busy || !can_uninstall);
            cy += un_h + gap;
        }
    }

    /* 功能与使用说明 */
    typedef struct {
        const char *name;
        const char *desc;
    } AboutFeature;
    const AboutFeature feats[9] = {
        { "首页", "文件校验、挂载 / 卸载与一键挂载" },
        { "个性功能", "副驾出风口、欢迎动画、前雾灯、喇叭" },
        { "行车播放", "剧场/视频/游戏与车鱼视听放行" },
        { "辅助驾驶", "召唤距离、自动换挡、AP 限速" },
        { "FSD控制权", "12 个 FSD 判断函数（GUI / VAPI）" },
        { "驾驶动态", "牵引力控制与加速模式" },
        { "红绿灯和停车标志", "交通灯 / 停车标志控制（GUI / VAPI）" },
        { "OTA屏蔽与弹窗", "屏蔽 OTA 检查、弹窗与状态栏图标" },
        { "系统功能", "配置变更不自动重启、远程摄像头、喷漆车间车膜" }
    };
    const int feat_n = 9;
    const int feat_rows = (feat_n + 1) / 2;
    const char *tip =
        "使用提示：修改补丁后需重启 QtCar 生效；涉及 VAPI 的补丁需同时重启 qtcar-vehicle，远程摄像头访问还需重启 QtCarServer（qtcar-carserver）；"
        "车机 OTA 更新后固件偏移可能变化，请先点击「刷新状态」核对补丁数据。\n"
        "感谢每一位在车机上测试、折腾并反馈的朋友。";
    const float feat_row_h = 56.0f;
    float tip_h = text_block_height(inner_w, 22.0f, tip, 12, 0);
    float c3_h = 20.0f + 24.0f + 12.0f + (float)feat_rows * feat_row_h + 12.0f + 1.0f + 14.0f + tip_h + 20.0f;
    g2_rrect(x, cy, w, c3_h, 14, C_EMPTY_BG);
    g2_rrect_line(x, cy, w, c3_h, 14, 1.0f, C_EMPTY_LINE);
    text_draw(x + pad, baseline_in(cy + 20.0f, 24.0f, 16), "功能与使用说明", 16, 1, C_EMPTY_TITLE);
    float fy = cy + 20.0f + 24.0f + 12.0f;
    for (int i = 0; i < feat_n; i++) {
        int r = i / 2;
        int c = i % 2;
        float gx = x + pad + c * (col_w + col_gap);
        float ty = fy + r * feat_row_h;
        g2_circle(gx + 4.0f, ty + 10.0f, 3.2f, C_ACCENT);
        text_draw(gx + 18.0f, baseline_in(ty + 1.0f, 22.0f, 14), feats[i].name, 14, 1, C_TEXT);
        text_draw(gx + 18.0f, baseline_in(ty + 25.0f, 20.0f, 12), feats[i].desc, 12, 0, C_MUTED);
    }
    float ty2 = fy + (float)feat_rows * feat_row_h + 12.0f;
    g2_rect(x + pad, ty2, inner_w, 1.0f, C_RULE);
    text_draw_block(x + pad, ty2 + 14.0f, inner_w, 22.0f, tip, 12, 0, C_MUTED, 0);
    cy += c3_h;

    *out_h = cy - y;
}

static void draw_main(App *a, float sw)
{
    const PageDef *pg = &PAGES[a->page];
    float pad_l = a->w >= 1500 ? 56.0f : 40.0f;
    float pad_r = pad_l;
    float avail = (float)a->w - sw - pad_l - pad_r;
    if (avail > 1440.0f) avail = 1440.0f;
    if (avail < 200.0f) avail = 200.0f;
    float x0 = sw + pad_l;
    float x1 = x0 + avail;
    float lead_w = avail < 960.0f ? avail : 960.0f;
    float y = 40.0f - a->scroll;

    /* 页头 */
    text_draw(x0, baseline_in(y, 40, 30), pg->title, 30, 1, C_TITLE);
    {
        float bw = 18 + 16 + 8 + text_measure("刷新状态", 14, 0) + 18;
        float rbw = 18 + 16 + 8 + text_measure("重启 QtCar", 14, 0) + 18;
        float rx = x1 - bw - 12 - rbw;
        int rhov = a->has_mouse && pt_in((float)a->last_mx, (float)a->last_my, rx, y + 4, rbw, 44);
        draw_restart_button(a, rx, y + 4, rhov);
        int hov = a->has_mouse && pt_in((float)a->last_mx, (float)a->last_my, x1 - bw, y + 4, bw, 44);
        draw_refresh_button(a, x1 - bw, y + 4, hov, a->refreshing);
    }

    /* 导语 */
    float ly = y + 40 + 14;
    float lh = 27.0f;
    float lead_h = text_block_height(lead_w, lh, pg->lead, 15, 0);
    text_draw_block(x0, ly, lead_w, lh, pg->lead, 15, 0, C_LEAD, 0);
    float lead_bottom = ly + lead_h;

    /* 分隔线 */
    float ry = lead_bottom + 26;
    g2_rect(x0, ry, avail, 1, C_RULE);

    float fy;
    if (a->page == 0) {
        /* 首页：挂载状态 */
        float cy = ry + 28;
        text_draw(x0, baseline_in(cy, 20, 13), "挂载状态", 13, 0, C_SECTION);
        float ey = cy + 20 + 12;
        float eh = 0;
        draw_home_control(a, x0, ey, avail, &eh);
        fy = ey + eh + 44;
    } else {
        float ey = ry + 28;
        float eh = 0;
        if (a->page == 1) draw_personal_control(a, x0, ey, avail, &eh);
        else if (a->page == 2) draw_theater_control(a, x0, ey, avail, &eh);
        else if (a->page == 3) draw_ap_control(a, x0, ey, avail, &eh);
        else if (a->page == 4) draw_fsd_ctrl_control(a, x0, ey, avail, &eh);
        else if (a->page == 5) draw_drive_control(a, x0, ey, avail, &eh);
        else if (a->page == 6) draw_tls_control(a, x0, ey, avail, &eh);
        else if (a->page == 7) draw_ota_control(a, x0, ey, avail, &eh);
        else if (a->page == 8) draw_sys_control(a, x0, ey, avail, &eh);
        else if (a->page == 9) draw_about_control(a, x0, ey, avail, &eh);
        else draw_empty_state(a, pg, x0, ey, avail, &eh);
        fy = ey + eh + 44;
    }

    a->content_h = fy + 16 + a->scroll;
}

/* ------------------------------------------------------------------ 轻提示 */
static void draw_toast(App *a)
{
    if (!a->toast_kind || !a->toast[0]) return;
    uint32_t accent = a->toast_kind == 1 ? C_OK : (a->toast_kind == 2 ? C_WARN : C_ERR);
    /* 提示框只在右侧主内容区内居中/换行，不跨到左侧栏遮挡标题与底部版本文字 */
    float sw = side_width(a);
    float avail = (float)a->w - sw;
    const float pad_l = 26 + 24 + 12, pad_r = 24;
    int tw = text_measure(a->toast, 16, 1);
    float maxw = avail - 40.f - (pad_l + pad_r);
    if (maxw < 120.f) maxw = 120.f;
    float bw = (float)tw <= maxw ? pad_l + tw + pad_r : maxw + pad_l + pad_r;
    float bh = 64;
    float th = text_block_height(maxw, 18, a->toast, 16, 1);
    if (th + 38 > bh) bh = th + 38;
    float x = sw + (avail - bw) * 0.5f;
    if (x < sw + 12) x = sw + 12;
    if (x + bw > (float)a->w - 12) x = (float)a->w - 12 - bw;
    float y = (float)a->h - 34 - bh;
    /* 大号高对比提示：彩色描边 + 左侧色条 + 加粗文字 */
    g2_rrect(x, y, bw, bh, 16, C_TOAST_BG);
    g2_rrect_line(x, y, bw, bh, 16, 2.5f, accent);
    g2_rrect(x + 10, y + 12, 5, bh - 24, 2.5f, accent);
    float icx = x + 26 + 12, icy = y + bh * 0.5f;
    if (a->toast_kind == 1) icon_check(icx, icy, 24, C_OK);
    else if (a->toast_kind == 2) icon_warn(icx, icy, 22, C_WARN, C_TOAST_BG);
    else icon_warn(icx, icy, 22, C_ERR, C_TOAST_BG);
    text_draw_block(x + pad_l, y + (bh - th) * 0.5f, maxw, 18, a->toast, 16, 1, C_TOAST_FG, 0);
}

/* ------------------------------------------------------------------ 对外：绘制 */
void ui_draw(App *a)
{
    a->hot_n = 0;
    float sw = side_width(a);
    g2_begin(a->w, a->h, C_BG_MAIN);
    g2_set_clip(sw, 0, (float)a->w - sw, (float)a->h);
    draw_main(a, sw);
    g2_clear_clip();
    draw_sidebar(a, sw);
    draw_toast(a);
    g2_end();

    float maxs = a->content_h - (float)a->h;
    if (maxs < 0) maxs = 0;
    a->max_scroll = maxs;
    if (a->scroll > maxs) { a->scroll = maxs; a->dirty = 1; }
    if (a->scroll < 0) a->scroll = 0;
}

/* ------------------------------------------------------------------ 对外：交互 */
int ui_hit(App *a, float x, float y)
{
    for (int i = a->hot_n - 1; i >= 0; i--) {
        Hot *h = &a->hots[i];
        if (pt_in(x, y, h->x, h->y, h->w, h->h)) return h->id;
    }
    return -1;
}

static void home_mount_action(App *a, int idx);
static void home_unbind_action(App *a, int idx);
static void home_delete_action(App *a, int idx);
static void home_copy_action(App *a);
static void home_mount_all_action(App *a);

/* 读取 runit 服务 pid：输出形如 run: /service/x: (pid 123) ...；未运行返回 0 */
static int service_pid(const char *svc)
{
    char cmd[512];
    const char *custom = getenv("PATCHMANAGER_SV_STATUS_CMD");
    if (custom && *custom) snprintf(cmd, sizeof cmd, "%s %s 2>/dev/null", custom, svc);
    else snprintf(cmd, sizeof cmd, "/sbin/sv status /service/%s 2>/dev/null", svc);
    FILE *f = popen(cmd, "r");
    if (!f) return 0;
    char line[512];
    int pid = 0;
    while (fgets(line, sizeof line, f)) {
        char *p = strstr(line, "(pid ");
        if (p && strncmp(line, "run:", 4) == 0) {
            pid = atoi(p + 5);
            break;
        }
    }
    pclose(f);
    return pid;
}

/* 重启 runit 服务：后台异步执行（双击 fork + setsid，避免阻塞界面） */
static void restart_service(App *a, const char *env_key, const char *default_cmd, const char *toast_msg)
{
    const char *cmd = getenv(env_key);
    if (!cmd || !*cmd) cmd = default_cmd;
    a->toast_kind = 2;
    snprintf(a->toast, sizeof a->toast, "%s", toast_msg);
    a->toast_until = a->now + 12.0;
    a->dirty = 1;
    pid_t p = fork();
    if (p == 0) {
        setsid();
        pid_t p2 = fork();
        if (p2 == 0) {
            execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
            _exit(127);
        }
        _exit(0);
    }
    if (p > 0) waitpid(p, NULL, 0);
}

/* 重启 QtCar：顺带重启 qtcar-vehicle，QtCar 重启后本应用窗口会被关闭 */
static void restart_qtcar(App *a)
{
    restart_service(a, "PATCHMANAGER_RESTART_CMD",
                    "/sbin/sv restart /service/qtcar-vehicle >/dev/null 2>&1; "
                    "/sbin/sv restart /service/qtcar >/dev/null 2>&1",
                    "正在重启 QtCar 与 qtcar-vehicle，中控约 10 秒后恢复…");
}

/* 重启可轮询结果的服务：记录旧 pid，稍后确认新 pid 已拉起 */
static void restart_tracked_service(App *a, int which, const char *svc,
                                    const char *env_key, const char *default_cmd,
                                    const char *toast_msg)
{
    a->restart_pending = which;
    a->restart_old_pid = service_pid(svc);
    a->restart_deadline = a->now + 8.0;
    a->restart_next_poll = a->now + 0.35;
    restart_service(a, env_key, default_cmd, toast_msg);
}

static void restart_qtcar_vehicle(App *a)
{
    restart_tracked_service(a, 1, "qtcar-vehicle",
                            "PATCHMANAGER_RESTART_VEHICLE_CMD",
                            "/sbin/sv restart /service/qtcar-vehicle >/dev/null 2>&1",
                            "正在重启 qtcar-vehicle…");
}

static void restart_qtcar_carserver(App *a)
{
    restart_tracked_service(a, 2, "qtcar-carserver",
                            "PATCHMANAGER_RESTART_CARSERVER_CMD",
                            "/sbin/sv restart /service/qtcar-carserver >/dev/null 2>&1",
                            "正在重启 qtcar-carserver…");
}

/* 重启车鱼服务（tesla.vohico）：切回 vohico 配置后按 sv up → sv restart 重启 WebApp 服务。
 * 车鱼与 patchmanager 共用 /service/chromium，重启后本窗口会关闭、车鱼接管屏幕。 */
static void restart_cheyu_service(App *a)
{
    restart_service(a, "PATCHMANAGER_RESTART_CHEYU_CMD",
                    "printf %s /usr/tesla/UI/assets/web-apps/tesla.vohico > /opt/games/run/chromium/config.active 2>/dev/null; "
                    "/sbin/sv up /service/chromium-webapp-adapter >/dev/null 2>&1; "
                    "/sbin/sv restart /service/chromium-webapp-adapter >/dev/null 2>&1; "
                    "/sbin/sv up /service/chromium-input >/dev/null 2>&1; "
                    "/sbin/sv restart /service/chromium-input >/dev/null 2>&1; "
                    "/sbin/sv up /service/chromium >/dev/null 2>&1; "
                    "/sbin/sv restart /service/chromium >/dev/null 2>&1",
                    "正在重启车鱼视听服务…");
}

/* 进入特斯拉维护模式（Service Mode）：停止 QtCar 后写入 GUI_serviceMode / AMGUI_serviceMode，
 * 再启动 QtCar 让中控重新加载并显示维护模式界面。 */
static void enter_service_mode(App *a)
{
    restart_service(a, "PATCHMANAGER_ENTER_SERVICE_MODE_CMD",
                    "/sbin/sv stop /service/qtcar >/dev/null 2>&1; "
                    "sleep 1; "
                    "/usr/bin/sqlite3 /home/tesla/.Tesla/data/QtCarSettings.db "
                    "\"UPDATE data SET value=X'000000010001', time=strftime('%s','now') "
                    "WHERE key IN ('DataValues/GUI_serviceMode','DataValues/AMGUI_serviceMode');\" "
                    ">/dev/null 2>&1; "
                    "/sbin/sv start /service/qtcar >/dev/null 2>&1",
                    "正在进入维护模式，中控约 10 秒后恢复…");
}

/* ------------------------------------------------------------------ 在线更新 */
static void update_trim_line(char *s)
{
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = 0;
}

static void update_read_status(App *a)
{
    if (!a->home_dir[0]) return;
    char path[700];
    snprintf(path, sizeof path, "%s/update/status.txt", a->home_dir);
    FILE *f = fopen(path, "r");
    if (!f) return;
    char phase[24] = "", latest[32] = "", notes[192] = "", msg[192] = "";
    char line[512];
    while (fgets(line, sizeof line, f)) {
        update_trim_line(line);
        if (!strncmp(line, "phase=", 6)) snprintf(phase, sizeof phase, "%s", line + 6);
        else if (!strncmp(line, "latest=", 7)) snprintf(latest, sizeof latest, "%s", line + 7);
        else if (!strncmp(line, "notes=", 6)) snprintf(notes, sizeof notes, "%s", line + 6);
        else if (!strncmp(line, "message=", 8)) snprintf(msg, sizeof msg, "%s", line + 8);
    }
    fclose(f);
    if (!phase[0]) return;
    int busy = !strcmp(phase, "checking") || !strcmp(phase, "downloading") ||
               !strcmp(phase, "installing") || !strcmp(phase, "restarting");
    if (strcmp(phase, a->update_phase) != 0 || strcmp(latest, a->update_latest) != 0 ||
        strcmp(notes, a->update_notes) != 0 || strcmp(msg, a->update_msg) != 0 ||
        busy != a->update_busy) {
        snprintf(a->update_phase, sizeof a->update_phase, "%s", phase);
        snprintf(a->update_latest, sizeof a->update_latest, "%s", latest);
        snprintf(a->update_notes, sizeof a->update_notes, "%s", notes);
        snprintf(a->update_msg, sizeof a->update_msg, "%s", msg);
        a->update_busy = busy;
        a->dirty = 1;
    }
}

/* 后台运行 scripts/update.sh check|apply；脚本独立于守护进程，重启 patch管理器时不会被一起终止 */
static void update_launch(App *a, const char *action)
{
    if (a->update_busy) {
        a->toast_kind = 2;
        snprintf(a->toast, sizeof a->toast, "更新任务正在进行中，请稍候…");
        a->toast_until = a->now + 3.0;
        a->dirty = 1;
        return;
    }
    if (!a->home_dir[0]) return;
    char dir[700], log_path[760], script[820];
    snprintf(dir, sizeof dir, "%s/update", a->home_dir);
    mkdir(dir, 0755);
    const char *ov = getenv("PATCHMANAGER_UPDATE_SCRIPT");
    if (ov && *ov) snprintf(script, sizeof script, "%s", ov);
    else snprintf(script, sizeof script, "%s/scripts/update.sh", a->home_dir);
    if (access(script, R_OK) != 0) {
        a->toast_kind = 3;
        snprintf(a->toast, sizeof a->toast, "未找到更新脚本：%.110s", script);
        a->toast_until = a->now + 5.0;
        a->dirty = 1;
        return;
    }
    snprintf(log_path, sizeof log_path, "%s/update.log", dir);

    a->update_busy = 1;
    snprintf(a->update_phase, sizeof a->update_phase, "%s",
             !strcmp(action, "check") ? "checking" : "downloading");
    snprintf(a->update_latest, sizeof a->update_latest, "%s", "");
    snprintf(a->update_notes, sizeof a->update_notes, "%s", "");
    snprintf(a->update_msg, sizeof a->update_msg, "%s",
             !strcmp(action, "check") ? "正在检查更新…" : "正在准备下载更新…");
    a->update_next_poll = a->now + 0.25;
    a->toast_kind = 2;
    snprintf(a->toast, sizeof a->toast, "%s",
             !strcmp(action, "check") ? "正在检查更新…" : "正在下载并安装更新…");
    a->toast_until = a->now + 4.0;
    a->dirty = 1;

    const char *act = action;
    pid_t p = fork();
    if (p == 0) {
        setsid();
        pid_t p2 = fork();
        if (p2 == 0) {
            setenv("PATCHMANAGER_HOME", a->home_dir, 1);
            setenv("PATCHMANAGER_CURRENT_VERSION", PM_VERSION, 1);
            int fd = open(log_path, O_WRONLY | O_CREAT | O_APPEND, 0644);
            if (fd >= 0) {
                dup2(fd, STDERR_FILENO);
                dup2(fd, STDOUT_FILENO);
                if (fd > STDERR_FILENO) close(fd);
            }
            execl("/bin/sh", "sh", script, act, (char *)NULL);
            _exit(127);
        }
        _exit(0);
    }
    if (p > 0) waitpid(p, NULL, 0);
}

/* 后台运行 scripts/uninstall.sh；脚本独立于守护进程，会停止本程序并恢复原厂文件 */
static void uninstall_launch(App *a)
{
    if (!a->home_dir[0]) return;
    if (strcmp(a->home_dir, "/var/wany/patchmanager") != 0) {
        a->toast_kind = 3;
        snprintf(a->toast, sizeof a->toast, "仅支持卸载车机上的 /var/wany/patchmanager");
        a->toast_until = a->now + 4.0;
        a->dirty = 1;
        return;
    }
    char script[820];
    snprintf(script, sizeof script, "%s/scripts/uninstall.sh", a->home_dir);
    if (access(script, R_OK) != 0) {
        a->toast_kind = 3;
        snprintf(a->toast, sizeof a->toast, "未找到卸载脚本：%.110s", script);
        a->toast_until = a->now + 5.0;
        a->dirty = 1;
        return;
    }

    a->uninstall_confirm = 0;
    a->uninstall_busy = 1;
    a->toast_kind = 2;
    snprintf(a->toast, sizeof a->toast, "正在卸载 Patch管理器…");
    a->toast_until = a->now + 10.0;
    a->dirty = 1;

    pid_t p = fork();
    if (p == 0) {
        setsid();
        pid_t p2 = fork();
        if (p2 == 0) {
            setenv("PATCHMANAGER_HOME", a->home_dir, 1);
            int fd = open("/dev/null", O_WRONLY);
            if (fd >= 0) {
                dup2(fd, STDERR_FILENO);
                dup2(fd, STDOUT_FILENO);
                if (fd > STDERR_FILENO) close(fd);
            }
            execl("/bin/sh", "sh", script, (char *)NULL);
            _exit(127);
        }
        _exit(0);
    }
    if (p > 0) waitpid(p, NULL, 0);
}

void ui_activate(App *a, int id)
{
    a->dirty = 1;
    if (id >= HOT_NAV_BASE && id < HOT_NAV_BASE + PM_PAGE_COUNT) {
        if (a->page != id - HOT_NAV_BASE) a->uninstall_confirm = 0;
        a->page = id - HOT_NAV_BASE;
        a->scroll = 0;
        if (a->page == 0) patch_mounts_scan(&a->mounts);
        refresh_page_patch_status(a);
        if (a->page == 1) personal_patch_read_all(&a->personal);
        if (a->page == 2) theater_patch_read_all(&a->theater);
        if (a->page == 3) ap_patch_read_all(&a->ap);
        if (a->page == 4) fsd_ctrl_patch_read_all(&a->fsd_ctrl);
        if (a->page == 5) drive_patch_read_all(&a->drive);
        if (a->page == 6) tls_patch_read_all(&a->tls);
        if (a->page == 7) ota_patch_read_all(&a->ota);
        if (a->page == 8) sys_patch_read_all(&a->sys);
        return;
    }
    if (id == HOT_COLLAPSE) {
        a->collapsed = !a->collapsed;
        app_save_prefs(a);
        return;
    }
    if (id == HOT_REFRESH) {
        patch_mounts_scan(&a->mounts);
        refresh_page_patch_status(a);
        personal_patch_read_all(&a->personal);
        theater_patch_read_all(&a->theater);
        ap_patch_read_all(&a->ap);
        fsd_ctrl_patch_read_all(&a->fsd_ctrl);
        drive_patch_read_all(&a->drive);
        tls_patch_read_all(&a->tls);
        ota_patch_read_all(&a->ota);
        sys_patch_read_all(&a->sys);
        if (!a->refreshing) {
            a->refreshing = 1;
            a->refresh_until = a->now + 0.75;
        }
        return;
    }
    if (id == HOT_RESTART) {
        restart_qtcar(a);
        return;
    }
    if (id == HOT_RESTART_VEHICLE) {
        restart_qtcar_vehicle(a);
        return;
    }
    if (id == HOT_RESTART_CARSERVER) {
        restart_qtcar_carserver(a);
        return;
    }
    if (id == HOT_RESTART_CHEYU) {
        restart_cheyu_service(a);
        return;
    }
    if (id == HOT_ENTER_SERVICE_MODE) {
        enter_service_mode(a);
        return;
    }
    if (id == HOT_UPDATE_CHECK) {
        update_launch(a, "check");
        return;
    }
    if (id == HOT_UPDATE_APPLY) {
        if (!strcmp(a->update_phase, "available") && !a->update_busy) update_launch(a, "apply");
        else {
            a->toast_kind = 2;
            snprintf(a->toast, sizeof a->toast, "请先检查更新并等待发现新版本");
            a->toast_until = a->now + 3.0;
            a->dirty = 1;
        }
        return;
    }
    if (id == HOT_UNINSTALL) {
        if (a->update_busy) {
            a->toast_kind = 2;
            snprintf(a->toast, sizeof a->toast, "更新任务正在进行中，请稍后再卸载");
            a->toast_until = a->now + 3.0;
            a->dirty = 1;
        } else {
            a->uninstall_confirm = 1;
            a->dirty = 1;
        }
        return;
    }
    if (id == HOT_UNINSTALL_CANCEL) {
        a->uninstall_confirm = 0;
        a->dirty = 1;
        return;
    }
    if (id == HOT_UNINSTALL_CONFIRM) {
        if (!a->uninstall_busy && !a->update_busy) uninstall_launch(a);
        return;
    }
    if (id == HOT_HOME_COPY) {
        home_copy_action(a);
        return;
    }
    if (id == HOT_HOME_MOUNT_ALL) {
        home_mount_all_action(a);
        return;
    }
    if (id >= HOT_HOME_ACTION_BASE && id < HOT_HOME_ACTION_BASE + PATCH_MOUNT_MAX) {
        home_mount_action(a, id - HOT_HOME_ACTION_BASE);
        return;
    }
    if (id >= HOT_HOME_UNMOUNT_BASE && id < HOT_HOME_UNMOUNT_BASE + PATCH_MOUNT_MAX) {
        home_unbind_action(a, id - HOT_HOME_UNMOUNT_BASE);
        return;
    }
    if (id >= HOT_HOME_DELETE_BASE && id < HOT_HOME_DELETE_BASE + PATCH_MOUNT_MAX) {
        home_delete_action(a, id - HOT_HOME_DELETE_BASE);
        return;
    }
    if (id >= HOT_PAGE_BASE) pages_action(a, id);
}

void ui_pointer_down(App *a, float x, float y)
{
    a->has_mouse = 1;
    a->last_mx = (int)x; a->last_my = (int)y;
    a->mouse_down = 1;
    a->dragging_moved = 0;
    a->press_x = x; a->press_y = y;
    a->drag_start_scroll = a->scroll;
    a->pressed_id = ui_hit(a, x, y);
    a->dirty = 1;
}

void ui_pointer_move(App *a, float x, float y)
{
    a->has_mouse = 1;
    a->last_mx = (int)x; a->last_my = (int)y;
    if (a->mouse_down) {
        float sw = side_width(a);
        if (a->press_x >= sw) {
            float dy = y - a->press_y;
            if (!a->dragging_moved && fabsf(dy) > 6.0f) {
                a->dragging_moved = 1;
                a->pressed_id = -1;
            }
            if (a->dragging_moved) {
                float s = a->drag_start_scroll - dy;
                if (s < 0) s = 0;
                if (s > a->max_scroll) s = a->max_scroll;
                a->scroll = s;
            }
        }
    }
    a->hover_id = ui_hit(a, x, y);
    a->dirty = 1;
}

void ui_pointer_up(App *a, float x, float y)
{
    if (a->mouse_down && !a->dragging_moved) {
        int id = ui_hit(a, x, y);
        if (id != -1 && id == a->pressed_id) ui_activate(a, id);
    }
    a->mouse_down = 0;
    a->pressed_id = -1;
    a->dragging_moved = 0;
    a->dirty = 1;
}

void ui_scroll(App *a, float dy)
{
    float s = a->scroll + dy;
    if (s < 0) s = 0;
    if (s > a->max_scroll) s = a->max_scroll;
    if (s != a->scroll) { a->scroll = s; a->dirty = 1; }
}

/* ------------------------------------------------------------------ 计时器 */
void ui_tick(App *a)
{
    if (a->refreshing && a->now >= a->refresh_until) {
        a->refreshing = 0;
        a->toast_kind = 1;
        if (a->page == 0) {
            if (!a->mounts.dir_ok) {
                a->toast_kind = 3;
                snprintf(a->toast, sizeof a->toast, "已刷新 · %.120s", a->mounts.err);
            } else {
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已挂载 %d / 共 %d 个补丁文件",
                         a->mounts.mounted_n, a->mounts.n);
            }
        } else if (a->page == 1) {
            int on_n = a->personal.on_n;
            int total = PERSONAL_PATCH_COUNT;
            int unknown_n = a->personal.unknown_n;
            if (unknown_n)
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d，另有 %d 项未知",
                         on_n, total, unknown_n);
            else
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d", on_n, total);
        } else if (a->page == 2) {
            if (a->theater.unknown_n)
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d，另有 %d 项未知",
                         a->theater.on_n, THEATER_PATCH_COUNT, a->theater.unknown_n);
            else
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d",
                         a->theater.on_n, THEATER_PATCH_COUNT);
        } else if (a->page == 3) {
            if (a->ap.unknown_n)
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d，另有 %d 项未知",
                         a->ap.on_n, AP_PATCH_COUNT, a->ap.unknown_n);
            else
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d",
                         a->ap.on_n, AP_PATCH_COUNT);
        } else if (a->page == 4) {
            if (a->fsd_ctrl.unknown_n)
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d，另有 %d 项未知",
                         a->fsd_ctrl.on_n, FSD_CTRL_PATCH_COUNT, a->fsd_ctrl.unknown_n);
            else
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d",
                         a->fsd_ctrl.on_n, FSD_CTRL_PATCH_COUNT);
        } else if (a->page == 5) {
            if (a->drive.unknown_n)
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d，另有 %d 项未知",
                         a->drive.on_n, DRIVE_PATCH_COUNT, a->drive.unknown_n);
            else
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d",
                         a->drive.on_n, DRIVE_PATCH_COUNT);
        } else if (a->page == 6) {
            if (a->tls.unknown_n)
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d，另有 %d 项未知",
                         a->tls.on_n, TLS_PATCH_COUNT, a->tls.unknown_n);
            else
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d",
                         a->tls.on_n, TLS_PATCH_COUNT);
        } else if (a->page == 7) {
            if (a->ota.unknown_n)
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d，另有 %d 项未知",
                         a->ota.on_n, OTA_PATCH_COUNT, a->ota.unknown_n);
            else
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d",
                         a->ota.on_n, OTA_PATCH_COUNT);
        } else if (a->page == 8) {
            if (a->sys.unknown_n)
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d，另有 %d 项未知",
                         a->sys.on_n, SYS_PATCH_COUNT, a->sys.unknown_n);
            else
                snprintf(a->toast, sizeof a->toast, "已刷新 · 已开启 %d/%d",
                         a->sys.on_n, SYS_PATCH_COUNT);
        } else {
            snprintf(a->toast, sizeof a->toast, "已刷新");
        }
        a->toast_until = a->now + 2.4;
        a->dirty = 1;
    }
    if (a->restart_pending && a->now >= a->restart_next_poll) {
        const char *svc = a->restart_pending == 1 ? "qtcar-vehicle" : "qtcar-carserver";
        int pid = service_pid(svc);
        if (pid > 0 && (a->restart_old_pid <= 0 || pid != a->restart_old_pid)) {
            a->toast_kind = 1;
            snprintf(a->toast, sizeof a->toast, "%s 重启成功", svc);
            a->toast_until = a->now + 5.0;
            a->restart_pending = 0;
            a->dirty = 1;
        } else if (a->now >= a->restart_deadline) {
            a->toast_kind = 3;
            snprintf(a->toast, sizeof a->toast, "%s 重启失败（服务未恢复）", svc);
            a->toast_until = a->now + 7.0;
            a->restart_pending = 0;
            a->dirty = 1;
        } else {
            a->restart_next_poll = a->now + 0.4;
        }
    }
    if ((a->update_busy || a->page == 9) && a->now >= a->update_next_poll) {
        update_read_status(a);
        a->update_next_poll = a->now + 0.4;
    }
    if (a->toast_kind && a->now >= a->toast_until) {
        a->toast_kind = 0;
        a->dirty = 1;
    }
}

double ui_next_timer(App *a)
{
    double next = -1.0;
    if (a->refreshing) next = a->refresh_until - a->now;
    if (a->toast_kind) {
        double t = a->toast_until - a->now;
        if (next < 0 || t < next) next = t;
    }
    if (a->restart_pending) {
        double t = a->restart_next_poll - a->now;
        if (t < 0) t = 0;
        if (next < 0 || t < next) next = t;
    }
    if (a->update_busy || a->page == 9) {
        double t = a->update_next_poll - a->now;
        if (t < 0) t = 0;
        if (next < 0 || t < next) next = t;
    }
    return next;
}

int ui_animating(App *a)
{
    return a->refreshing;
}

/* ------------------------------------------------------------------ 偏好读写 */
void app_init(App *a, const char *home, const char *firmware)
{
    memset(a, 0, sizeof *a);
    a->page = 0;
    a->scroll = 0;
    a->press_x = -1; a->press_y = -1;
    a->pressed_id = -1; a->hover_id = -1;
    a->dirty = 1;
    if (home) snprintf(a->home_dir, sizeof a->home_dir, "%s", home);
    snprintf(a->firmware, sizeof a->firmware, "%s", (firmware && *firmware) ? firmware : PM_FIRMWARE_DEFAULT);
    personal_patch_read_all(&a->personal);
    theater_patch_read_all(&a->theater);
    ap_patch_read_all(&a->ap);
    fsd_ctrl_patch_read_all(&a->fsd_ctrl);
    drive_patch_read_all(&a->drive);
    tls_patch_read_all(&a->tls);
    ota_patch_read_all(&a->ota);
    sys_patch_read_all(&a->sys);
    patch_mounts_scan(&a->mounts);
    refresh_page_patch_status(a);
    update_read_status(a);
}

void app_load_prefs(App *a)
{
    if (!a->home_dir[0]) return;
    char path[600];
    snprintf(path, sizeof path, "%s/sidebar.collapsed", a->home_dir);
    FILE *f = fopen(path, "r");
    if (!f) return;
    int v = 0;
    if (fscanf(f, "%d", &v) == 1) a->collapsed = v ? 1 : 0;
    fclose(f);
}

void app_save_prefs(App *a)
{
    if (!a->home_dir[0]) return;
    char path[600];
    snprintf(path, sizeof path, "%s/sidebar.collapsed", a->home_dir);
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "%d\n", a->collapsed ? 1 : 0);
    fclose(f);
}

/* 个性功能开关：未知/读取失败时禁用，只提示不写文件 */
static void personal_toggle(App *a, int idx)
{
    if (idx < 0 || idx >= PERSONAL_PATCH_COUNT) return;
    PersonalPatchItem *it = &a->personal.items[idx];
    const PersonalPatchDef *d = &PERSONAL_PATCH_DEFS[idx];
    if (it->state != 0 && it->state != 1) {
        a->toast_kind = 2;
        if (it->ok) {
            if (d->write_n > 1)
                snprintf(a->toast, sizeof a->toast, "%s项 %d 处机器码不一致或未知，开关已禁用", d->id, d->write_n);
            else
                snprintf(a->toast, sizeof a->toast, "%s项机器码 %.80s 未知，开关已禁用", d->id, it->code);
        } else
            snprintf(a->toast, sizeof a->toast, "%s项补丁读取失败，开关已禁用", d->id);
        a->toast_until = a->now + 3.4;
        a->dirty = 1;
        return;
    }
    int target = (it->state == 1) ? 0 : 1;
    if (personal_patch_set_item(&a->personal, idx, target) == 0) {
        a->toast_kind = 1;
        snprintf(a->toast, sizeof a->toast, target ? "已开启「%s」· 重启 QtCar 后生效"
                                                    : "已恢复原厂「%s」· 重启 QtCar 后生效",
                 d->title);
        a->toast_until = a->now + 2.8;
    } else {
        a->toast_kind = 3;
        PersonalPatchItem *after = &a->personal.items[idx];
        snprintf(a->toast, sizeof a->toast, "%s", after->err[0] ? after->err : "写入失败");
        a->toast_until = a->now + 3.4;
    }
    a->dirty = 1;
}

/* 首页「一键复制到patch目录」：把缺少的功能挂载文件从系统目录复制为 <name>.patch */
static void home_copy_action(App *a)
{
    int copied = 0;
    char err[256];
    err[0] = 0;
    if (patch_mounts_copy_missing(&a->mounts, &copied, err, sizeof err) == 0) {
        if (copied > 0) {
            a->toast_kind = 1;
            snprintf(a->toast, sizeof a->toast, "已复制 %d 个挂载文件到 patch 目录", copied);
        } else {
            a->toast_kind = 2;
            snprintf(a->toast, sizeof a->toast, "没有需要复制的挂载文件");
        }
    } else {
        a->toast_kind = 3;
        snprintf(a->toast, sizeof a->toast, "%.140s", err);
    }
    a->toast_until = a->now + 3.4;
    a->dirty = 1;
}

/* 首页每行「挂载 / 卸载」按钮：直接 mount --bind / umount2，完成后重新扫描状态 */
static void home_mount_action(App *a, int idx)
{
    if (idx < 0 || idx >= a->mounts.n) return;
    PatchEntry *e = &a->mounts.items[idx];
    char ppath[768];
    snprintf(ppath, sizeof ppath, "%s/%s", a->mounts.dir, e->file);
    char err[160];
    err[0] = 0;
    if (e->mount_state == PATCH_MOUNT_SELF) {
        if (patch_mount_unbind_all(e->target, err, sizeof err) == 0) {
            fprintf(stderr, "patchmanagerd: unbind-all %s (%s) ok\n", e->target, e->file);
            a->toast_kind = 1;
            snprintf(a->toast, sizeof a->toast, "已卸载全部挂载层（恢复原厂文件）· 重启 QtCar 后生效");
        } else {
            a->toast_kind = 3;
            snprintf(a->toast, sizeof a->toast, "%.130s", err);
        }
    } else if (e->target_ok) {
        int was_other = (e->mount_state == PATCH_MOUNT_OTHER);
        char prev_src[512];
        snprintf(prev_src, sizeof prev_src, "%s", e->mount_source);
        if (was_other) {
            /* 覆盖挂载：先卸掉所有其它来源层（如 /var/car-menu），只保留本目录补丁 */
            if (patch_mount_unbind_all(e->target, err, sizeof err) != 0) {
                fprintf(stderr, "patchmanagerd: cover unbind-all %s (%s) failed: %s\n", e->target, e->file, err);
                a->toast_kind = 3;
                snprintf(a->toast, sizeof a->toast, "%.130s", err);
                patch_mounts_scan(&a->mounts);
                a->toast_until = a->now + 3.0;
                a->dirty = 1;
                return;
            }
        }
        if (patch_mount_bind(ppath, e->target, err, sizeof err) == 0) {
            fprintf(stderr, "patchmanagerd: bind %s -> %s (%s) ok\n", ppath, e->target, e->file);
            a->toast_kind = 1;
            snprintf(a->toast, sizeof a->toast,
                     was_other ? "已覆盖挂载（已移除其它来源）· 重启 QtCar 后生效"
                               : "已挂载 · 重启 QtCar 后生效");
        } else {
            fprintf(stderr, "patchmanagerd: bind %s -> %s (%s) failed: %s\n", ppath, e->target, e->file, err);
            if (was_other && prev_src[0])
                (void)patch_mount_bind(prev_src, e->target, err, sizeof err);
            a->toast_kind = 3;
            snprintf(a->toast, sizeof a->toast, "%.130s", err);
        }
    }
    patch_mounts_scan(&a->mounts);
    a->toast_until = a->now + 3.0;
    a->dirty = 1;
}

/* 首页挂载卡片右上角「挂载全部」：把本目录所有未生效且目标存在的补丁文件挂载到系统路径；
 * 被其它来源挂载的项按「覆盖挂载」规则先移除其它来源层再挂载本目录补丁，失败时尽量恢复原来源。 */
static void home_mount_all_action(App *a)
{
    PatchMounts *pm = &a->mounts;
    if (!pm->dir_ok) {
        a->toast_kind = 3;
        snprintf(a->toast, sizeof a->toast, "%.130s", pm->err[0] ? pm->err : "补丁目录不可用");
        a->toast_until = a->now + 3.4;
        a->dirty = 1;
        return;
    }
    int all_mounted = pm->n > 0 && pm->mounted_n == pm->n && pm->other_n == 0;
    int mounted = 0, failed = 0, already = 0, skipped = 0, unbound = 0;
    char last_err[160];
    last_err[0] = 0;
    if (all_mounted) {
        for (int i = 0; i < pm->n; i++) {
            PatchEntry *e = &pm->items[i];
            if (e->mount_state != PATCH_MOUNT_SELF) continue;
            char err[160];
            err[0] = 0;
            if (patch_mount_unbind_all(e->target, err, sizeof err) == 0) {
                fprintf(stderr, "patchmanagerd: mount-all unbind-all %s (%s) ok\n",
                        e->target, e->file);
                unbound++;
            } else {
                failed++;
                snprintf(last_err, sizeof last_err, "%.130s", err);
                fprintf(stderr, "patchmanagerd: mount-all unbind-all %s (%s) failed: %s\n",
                        e->target, e->file, err);
            }
        }
        patch_mounts_scan(pm);
        refresh_page_patch_status(a);
        if (failed > 0) {
            a->toast_kind = 3;
            if (unbound > 0)
                snprintf(a->toast, sizeof a->toast, "已卸载 %d 个，%d 个失败：%.80s", unbound, failed, last_err);
            else
                snprintf(a->toast, sizeof a->toast, "卸载失败：%.120s", last_err);
        } else {
            a->toast_kind = 1;
            snprintf(a->toast, sizeof a->toast, "已卸载全部 %d 个补丁文件（恢复原厂）· 重启 QtCar 后生效", unbound);
        }
        a->toast_until = a->now + 3.4;
        a->dirty = 1;
        return;
    }
    for (int i = 0; i < pm->n; i++) {
        PatchEntry *e = &pm->items[i];
        if (e->mount_state == PATCH_MOUNT_SELF) { already++; continue; }
        if (!e->target_ok) { skipped++; continue; }

        char ppath[768];
        snprintf(ppath, sizeof ppath, "%s/%s", pm->dir, e->file);
        int was_other = (e->mount_state == PATCH_MOUNT_OTHER);
        char prev_src[512];
        snprintf(prev_src, sizeof prev_src, "%s", e->mount_source);
        char err[160];
        err[0] = 0;

        if (was_other && patch_mount_unbind_all(e->target, err, sizeof err) != 0) {
            failed++;
            snprintf(last_err, sizeof last_err, "%.130s", err);
            continue;
        }
        if (patch_mount_bind(ppath, e->target, err, sizeof err) == 0) {
            fprintf(stderr, "patchmanagerd: mount-all bind %s -> %s (%s) ok\n",
                    ppath, e->target, e->file);
            mounted++;
        } else {
            failed++;
            snprintf(last_err, sizeof last_err, "%.130s", err);
            fprintf(stderr, "patchmanagerd: mount-all bind %s -> %s (%s) failed: %s\n",
                    ppath, e->target, e->file, err);
            if (was_other && prev_src[0])
                (void)patch_mount_bind(prev_src, e->target, err, sizeof err);
        }
    }
    patch_mounts_scan(pm);
    refresh_page_patch_status(a);
    if (failed > 0) {
        a->toast_kind = 3;
        if (mounted > 0)
            snprintf(a->toast, sizeof a->toast, "已挂载 %d 个，%d 个失败：%.80s", mounted, failed, last_err);
        else
            snprintf(a->toast, sizeof a->toast, "挂载失败：%.120s", last_err);
    } else if (mounted > 0) {
        a->toast_kind = 1;
        if (skipped > 0)
            snprintf(a->toast, sizeof a->toast, "已挂载 %d 个补丁文件 · %d 个目标不存在已跳过", mounted, skipped);
        else
            snprintf(a->toast, sizeof a->toast, "已挂载全部 %d 个补丁文件 · 重启 QtCar 后生效", mounted);
    } else if (pm->n == 0) {
        a->toast_kind = 2;
        snprintf(a->toast, sizeof a->toast, "patch 目录里没有补丁文件");
    } else if (already == pm->n) {
        a->toast_kind = 2;
        snprintf(a->toast, sizeof a->toast, "全部补丁文件已挂载");
    } else {
        a->toast_kind = 2;
        snprintf(a->toast, sizeof a->toast, "没有可挂载的补丁文件（目标文件不存在）");
    }
    a->toast_until = a->now + 3.4;
    a->dirty = 1;
}

/* 首页每行「删除挂载文件」：目标仍有挂载（本目录或其它来源）时先取消挂载（恢复原厂文件）再删除补丁文件 */
static void home_delete_action(App *a, int idx)
{
    if (idx < 0 || idx >= a->mounts.n) return;
    PatchEntry *e = &a->mounts.items[idx];
    char ppath[768];
    snprintf(ppath, sizeof ppath, "%s/%s", a->mounts.dir, e->file);
    int was_mounted = (e->mount_state != PATCH_MOUNT_NONE);
    char err[160];
    err[0] = 0;
    if (was_mounted) {
        if (patch_mount_unbind_all(e->target, err, sizeof err) != 0) {
            fprintf(stderr, "patchmanagerd: delete unbind-all %s (%s) failed: %s\n",
                    e->target, e->file, err);
            a->toast_kind = 3;
            snprintf(a->toast, sizeof a->toast, "删除前取消挂载失败：%.90s", err);
            patch_mounts_scan(&a->mounts);
            a->toast_until = a->now + 3.4;
            a->dirty = 1;
            return;
        }
        fprintf(stderr, "patchmanagerd: delete unbind-all %s (%s) ok\n", e->target, e->file);
    }
    if (unlink(ppath) != 0) {
        snprintf(err, sizeof err, "删除失败：%s", strerror(errno));
        fprintf(stderr, "patchmanagerd: delete %s failed: %s\n", ppath, strerror(errno));
        a->toast_kind = 3;
        snprintf(a->toast, sizeof a->toast, "%.130s", err);
    } else {
        fprintf(stderr, "patchmanagerd: delete %s ok (unmounted_first=%d)\n", ppath, was_mounted);
        a->toast_kind = 1;
        if (was_mounted)
            snprintf(a->toast, sizeof a->toast, "已取消挂载并删除挂载文件 · 重启 QtCar 后生效");
        else
            snprintf(a->toast, sizeof a->toast, "已删除挂载文件");
    }
    patch_mounts_scan(&a->mounts);
    refresh_page_patch_status(a);
    a->toast_until = a->now + 3.0;
    a->dirty = 1;
}

/* 首页「其它来源」行的「卸载」：卸掉目标上所有挂载层（/var/car-menu 等），恢复原厂文件 */
static void home_unbind_action(App *a, int idx)
{
    if (idx < 0 || idx >= a->mounts.n) return;
    PatchEntry *e = &a->mounts.items[idx];
    char err[160];
    err[0] = 0;
    if (patch_mount_unbind_all(e->target, err, sizeof err) == 0) {
        fprintf(stderr, "patchmanagerd: unbind-all %s (%s) ok\n", e->target, e->file);
        a->toast_kind = 1;
        snprintf(a->toast, sizeof a->toast, "已卸载全部挂载层（恢复原厂文件）· 重启 QtCar 后生效");
    } else {
        a->toast_kind = 3;
        snprintf(a->toast, sizeof a->toast, "%.130s", err);
    }
    patch_mounts_scan(&a->mounts);
    a->toast_until = a->now + 3.0;
    a->dirty = 1;
}

/* OTA屏蔽与弹窗开关：未知/读取失败时禁用，只提示不写文件 */
static void ota_toggle(App *a, int idx)
{
    if (idx < 0 || idx >= OTA_PATCH_COUNT) return;
    OtaPatchItem *it = &a->ota.items[idx];
    const OtaPatchDef *d = &OTA_PATCH_DEFS[idx];
    if (it->state != 0 && it->state != 1) {
        a->toast_kind = 2;
        if (it->ok)
            snprintf(a->toast, sizeof a->toast, "%s项机器码 %s 未知，开关已禁用", d->id, it->code);
        else
            snprintf(a->toast, sizeof a->toast, "%s项补丁读取失败，开关已禁用", d->id);
        a->toast_until = a->now + 3.4;
        a->dirty = 1;
        return;
    }
    int target = (it->state == 1) ? 0 : 1;
    if (ota_patch_set_item(&a->ota, idx, target) == 0) {
        a->toast_kind = 1;
        snprintf(a->toast, sizeof a->toast, target ? "已开启「%s」· 重启 QtCar 后生效"
                                                    : "已恢复原厂「%s」· 重启 QtCar 后生效",
                 d->title);
        a->toast_until = a->now + 2.8;
    } else {
        a->toast_kind = 3;
        OtaPatchItem *after = &a->ota.items[idx];
        snprintf(a->toast, sizeof a->toast, "%s", after->err[0] ? after->err : "写入失败");
        a->toast_until = a->now + 3.4;
    }
    a->dirty = 1;
}

/* 行车播放开关：未知/读取失败时禁用，只提示不写文件 */
static void theater_toggle(App *a, int idx)
{
    if (idx < 0 || idx >= THEATER_PATCH_COUNT) return;
    TheaterPatchItem *it = &a->theater.items[idx];
    const TheaterPatchDef *d = &THEATER_PATCH_DEFS[idx];
    if (it->state != 0 && it->state != 1) {
        a->toast_kind = 2;
        if (it->ok)
            snprintf(a->toast, sizeof a->toast, "%s项机器码 %s 未知，开关已禁用", d->id, it->code);
        else
            snprintf(a->toast, sizeof a->toast, "%s项补丁读取失败，开关已禁用", d->id);
        a->toast_until = a->now + 3.4;
        a->dirty = 1;
        return;
    }
    int target = (it->state == 1) ? 0 : 1;
    if (theater_patch_set_item(&a->theater, idx, target) == 0) {
        a->toast_kind = 1;
        snprintf(a->toast, sizeof a->toast, target ? "已开启「%s」· 重启 QtCar 后生效"
                                                    : "已恢复原厂「%s」· 重启 QtCar 后生效",
                 d->title);
        a->toast_until = a->now + 2.8;
    } else {
        a->toast_kind = 3;
        TheaterPatchItem *after = &a->theater.items[idx];
        snprintf(a->toast, sizeof a->toast, "%s", after->err[0] ? after->err : "写入失败");
        a->toast_until = a->now + 3.4;
    }
    a->dirty = 1;
}

/* 辅助驾驶开关：未知/读取失败时禁用，只提示不写文件 */
static void ap_toggle(App *a, int idx)
{
    if (idx < 0 || idx >= AP_PATCH_COUNT) return;
    ApPatchItem *it = &a->ap.items[idx];
    const ApPatchDef *d = &AP_PATCH_DEFS[idx];
    if (it->state != 0 && it->state != 1) {
        a->toast_kind = 2;
        if (it->ok)
            snprintf(a->toast, sizeof a->toast, "%s项机器码 %s 未知，开关已禁用", d->id, it->code);
        else
            snprintf(a->toast, sizeof a->toast, "%s项补丁读取失败，开关已禁用", d->id);
        a->toast_until = a->now + 3.4;
        a->dirty = 1;
        return;
    }
    int target = (it->state == 1) ? 0 : 1;
    if (ap_patch_set_item(&a->ap, idx, target) == 0) {
        a->toast_kind = 1;
        snprintf(a->toast, sizeof a->toast, target ? "已开启「%s」· 需重启 QtCar 生效"
                                                    : "已恢复原厂「%s」· 需重启 QtCar 生效",
                 d->title);
        a->toast_until = a->now + 2.8;
    } else {
        a->toast_kind = 3;
        ApPatchItem *after = &a->ap.items[idx];
        snprintf(a->toast, sizeof a->toast, "%s", after->err[0] ? after->err : "写入失败");
        a->toast_until = a->now + 3.4;
    }
    a->dirty = 1;
}

/* FSD控制权单个开关：未知/部分写入时禁用，只提示不写文件 */
static void fsd_ctrl_toggle(App *a, int idx)
{
    if (idx < 0 || idx >= FSD_CTRL_PATCH_COUNT) return;
    FsdCtrlPatchItem *it = &a->fsd_ctrl.items[idx];
    const FsdCtrlPatchDef *d = &FSD_CTRL_PATCH_DEFS[idx];
    if (it->state != 0 && it->state != 1) {
        a->toast_kind = 2;
        if (it->ok && it->write_n > 1)
            snprintf(a->toast, sizeof a->toast,
                     "%s %s 的 %d 处中 %d 补丁 / %d 原厂 / %d 异常，开关已禁用",
                     d->id, d->title, it->write_n, it->applied_n, it->orig_n, it->bad_n);
        else if (it->ok)
            snprintf(a->toast, sizeof a->toast, "%s %s 机器码 %s 未知，开关已禁用",
                     d->id, d->title, it->code);
        else if (it->err[0])
            snprintf(a->toast, sizeof a->toast, "%.120s", it->err);
        else
            snprintf(a->toast, sizeof a->toast, "%s %s 补丁读取失败，开关已禁用", d->id, d->title);
        a->toast_until = a->now + 3.4;
        a->dirty = 1;
        return;
    }
    int target = (it->state == 1) ? 0 : 1;
    if (fsd_ctrl_patch_set_item(&a->fsd_ctrl, idx, target) == 0) {
        a->toast_kind = 1;
        snprintf(a->toast, sizeof a->toast, target ? "已开启「%s」· 重启 QtCar 与 qtcar-vehicle 后生效"
                                                    : "已恢复原厂「%s」· 重启 QtCar 与 qtcar-vehicle 后生效",
                 d->title);
        a->toast_until = a->now + 2.8;
    } else {
        a->toast_kind = 3;
        FsdCtrlPatchItem *after = &a->fsd_ctrl.items[idx];
        snprintf(a->toast, sizeof a->toast, "%.120s", after->err[0] ? after->err : "写入失败");
        a->toast_until = a->now + 3.4;
    }
    a->dirty = 1;
}

static void drive_toggle(App *a, int idx)
{
    if (idx < 0 || idx >= DRIVE_PATCH_COUNT) return;
    DrivePatchItem *it = &a->drive.items[idx];
    const DrivePatchDef *d = &DRIVE_PATCH_DEFS[idx];
    if (it->state != 0 && it->state != 1) {
        a->toast_kind = 2;
        if (it->ok)
            snprintf(a->toast, sizeof a->toast, "%s项机器码 %s 未知，开关已禁用", d->id, it->code);
        else
            snprintf(a->toast, sizeof a->toast, "%s项补丁读取失败，开关已禁用", d->id);
        a->toast_until = a->now + 3.4;
        a->dirty = 1;
        return;
    }
    int target = (it->state == 1) ? 0 : 1;
    if (drive_patch_set_item(&a->drive, idx, target) == 0) {
        a->toast_kind = 1;
        snprintf(a->toast, sizeof a->toast, target ? "已开启「%s」· 重启 QtCar 后生效"
                                                    : "已恢复原厂「%s」· 重启 QtCar 后生效",
                 d->title);
        a->toast_until = a->now + 2.8;
    } else {
        a->toast_kind = 3;
        DrivePatchItem *after = &a->drive.items[idx];
        snprintf(a->toast, sizeof a->toast, "%s", after->err[0] ? after->err : "写入失败");
        a->toast_until = a->now + 3.4;
    }
    a->dirty = 1;
}

static void tls_toggle(App *a, int idx)
{
    if (idx < 0 || idx >= TLS_PATCH_COUNT) return;
    TlsPatchItem *it = &a->tls.items[idx];
    const TlsPatchDef *d = &TLS_PATCH_DEFS[idx];
    if (it->state != 0 && it->state != 1) {
        a->toast_kind = 2;
        if (it->ok)
            snprintf(a->toast, sizeof a->toast, "%s项机器码 %s 未知，开关已禁用", d->id, it->code);
        else
            snprintf(a->toast, sizeof a->toast, "%s项补丁读取失败，开关已禁用", d->id);
        a->toast_until = a->now + 3.4;
        a->dirty = 1;
        return;
    }
    int target = (it->state == 1) ? 0 : 1;
    if (tls_patch_set_item(&a->tls, idx, target) == 0) {
        a->toast_kind = 1;
        snprintf(a->toast, sizeof a->toast, target ? "已开启「%s」· 重启 QtCar 后生效"
                                                    : "已恢复原厂「%s」· 重启 QtCar 后生效",
                 d->title);
        a->toast_until = a->now + 2.8;
    } else {
        a->toast_kind = 3;
        TlsPatchItem *after = &a->tls.items[idx];
        snprintf(a->toast, sizeof a->toast, "%s", after->err[0] ? after->err : "写入失败");
        a->toast_until = a->now + 3.4;
    }
    a->dirty = 1;
}

static int sys_def_uses_file(const SysPatchDef *d, const char *file_name)
{
    int nw = d->write_n;
    if (nw < 1) nw = 1;
    if (nw > SYS_MAX_WRITES) nw = SYS_MAX_WRITES;
    for (int k = 0; k < nw; k++) {
        if (d->w[k].file && strcmp(d->w[k].file, file_name) == 0) return 1;
    }
    return 0;
}

static void sys_toggle(App *a, int idx)
{
    if (idx < 0 || idx >= SYS_PATCH_COUNT) return;
    SysPatchItem *it = &a->sys.items[idx];
    const SysPatchDef *d = &SYS_PATCH_DEFS[idx];
    if (it->state != 0 && it->state != 1) {
        a->toast_kind = 2;
        if (it->ok && it->write_n > 1)
            snprintf(a->toast, sizeof a->toast,
                     "%s项 %d 处中 %d 补丁 / %d 原厂 / %d 异常，开关已禁用",
                     d->id, it->write_n, it->applied_n, it->orig_n, it->bad_n);
        else if (it->ok)
            snprintf(a->toast, sizeof a->toast, "%s项机器码 %s 未知，开关已禁用", d->id, it->code);
        else if (it->err[0])
            snprintf(a->toast, sizeof a->toast, "%s", it->err);
        else
            snprintf(a->toast, sizeof a->toast, "%s项补丁读取失败，开关已禁用", d->id);
        a->toast_until = a->now + 3.4;
        a->dirty = 1;
        return;
    }
    int target = (it->state == 1) ? 0 : 1;
    const char *need_restart = sys_def_uses_file(d, SYS_PATCH_FILE_SERVER)
                             ? "重启 QtCar 与 QtCarServer 后生效"
                             : (sys_def_uses_file(d, SYS_PATCH_FILE_VAPI)
                                ? "重启 QtCar 与 qtcar-vehicle 后生效"
                                : "重启 QtCar 后生效");
    if (sys_patch_set_item(&a->sys, idx, target) == 0) {
        a->toast_kind = 1;
        snprintf(a->toast, sizeof a->toast, target ? "已开启「%s」· %s"
                                                    : "已恢复原厂「%s」· %s",
                 d->title, need_restart);
        a->toast_until = a->now + 2.8;
    } else {
        a->toast_kind = 3;
        SysPatchItem *after = &a->sys.items[idx];
        snprintf(a->toast, sizeof a->toast, "%s", after->err[0] ? after->err : "写入失败");
        a->toast_until = a->now + 3.4;
    }
    a->dirty = 1;
}

/* 各功能页控件点击入口：后续加功能时在这里按 id 分发 */
void pages_action(App *a, int id)
{
    if (id >= HOT_PERSONAL_SWITCH_BASE && id < HOT_PERSONAL_SWITCH_BASE + PERSONAL_PATCH_COUNT) {
        personal_toggle(a, id - HOT_PERSONAL_SWITCH_BASE);
        return;
    }
    if (id >= HOT_AP_SWITCH && id < HOT_AP_SWITCH + AP_PATCH_COUNT) {
        ap_toggle(a, id - HOT_AP_SWITCH);
        return;
    }
    if (id >= HOT_FSD_CTRL_SWITCH_BASE && id < HOT_FSD_CTRL_SWITCH_BASE + FSD_CTRL_PATCH_COUNT) {
        fsd_ctrl_toggle(a, id - HOT_FSD_CTRL_SWITCH_BASE);
        return;
    }
    if (id >= HOT_DRIVE_SWITCH_BASE && id < HOT_DRIVE_SWITCH_BASE + DRIVE_PATCH_COUNT) {
        drive_toggle(a, id - HOT_DRIVE_SWITCH_BASE);
        return;
    }
    if (id >= HOT_TLS_SWITCH_BASE && id < HOT_TLS_SWITCH_BASE + TLS_PATCH_COUNT) {
        tls_toggle(a, id - HOT_TLS_SWITCH_BASE);
        return;
    }
    if (id >= HOT_THEATER_SWITCH_BASE && id < HOT_THEATER_SWITCH_BASE + THEATER_PATCH_COUNT) {
        theater_toggle(a, id - HOT_THEATER_SWITCH_BASE);
        return;
    }
    if (id >= HOT_OTA_SWITCH_BASE && id < HOT_OTA_SWITCH_BASE + OTA_PATCH_COUNT) {
        ota_toggle(a, id - HOT_OTA_SWITCH_BASE);
        return;
    }
    if (id >= HOT_SYS_SWITCH_BASE && id < HOT_SYS_SWITCH_BASE + SYS_PATCH_COUNT) {
        sys_toggle(a, id - HOT_SYS_SWITCH_BASE);
        return;
    }
}