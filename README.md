# patch管理器

特斯拉 MCU（AMD）车机（固件 `2026.26.300.12`）原生 webapp：**没有任何 HTML / Chromium**。
界面由 `patchmanagerd` 直接用 X11 + EGL + OpenGL ES 2.0 + FreeType 自绘（GPU 渲染），
`patchmanager-shell` 只是一个几十 KB 的薄壳，负责被特斯拉 webapp 启动器唤起并向守护进程要窗口，
整体采用守护进程 + 薄壳 + 启动器包的原生 webapp 架构。

当前版本 `0.1.66`：修复在线更新清单缓存滞后问题，检查更新优先使用实时镜像。

### 在线更新
- 更新入口：「关于」页 → 在线更新卡片 →「检查更新」/「立即更新」；
- 更新清单：优先从 jsDelivr CDN（`https://fastly.jsdelivr.net/gh/4328483/patch-manager@main/latest.json`）读取，支持 `gcore.jsdelivr.net`、`gh-proxy.com`、`ghproxy.net`、GitHub Raw 多源自动回退
- 安装包：GitHub Release 资产 `https://github.com/4328483/patch-manager/releases/download/vX.Y.Z/patch-manager-X.Y.Z.tar.gz`
- 更新脚本：`scripts/update.sh`，下载后校验大小、SHA256、包内 `SHA256SUMS`，安装前自动备份，失败自动回滚旧版本；
- 安装完成后同步启动器图标并重启 `patchmanagerd`，保留 `/var/wany/patchmanager/patch/` 等已有配置与补丁文件；
- 源码仓库：`https://github.com/4328483/patch-manager`。

### 0.1.66：修复在线更新清单缓存滞后
- 更新清单改为优先请求实时 GitHub 镜像（`gh-proxy.com`、`ghproxy.net`），`jsDelivr` 仅作为回退，避免 CDN 缓存旧版本导致检查更新误报已是最新；
- `update.sh apply` 每次安装前都会重新下载最新清单并校验，不再依赖本地旧缓存；
- 修复车机执行 `sh update.sh check` 仍显示旧版本的问题。

### 0.1.65：关于页新增卸载功能，在线更新多源修复
- 「关于」页新增「卸载 Patch管理器」卡片：点击后需二次确认，后台运行 `scripts/uninstall.sh`，停止 patch管理器、删除启动器图标、解除补丁挂载恢复原厂文件、删除安装与运行目录并重启 QtCar；仅当安装目录为标准 `/var/wany/patchmanager` 时允许操作；
- 在线更新清单改为 jsDelivr CDN 优先并支持 gh-proxy / ghproxy / GitHub Raw 自动回退，修复车机直连 GitHub Raw 被重置导致“无法下载更新清单”；
- `scripts/update.sh` 未设置版本环境变量时自动识别当前已安装版本，修复手动 `update.sh check` 报 `current=0.0.0`。

### 0.1.64：关于页新增 GitHub 在线更新
- 「关于」页新增「在线更新」卡片与「检查更新 / 立即更新」按钮：读取 GitHub Raw `latest.json` 比较版本，下载 GitHub Release 安装包并自动校验大小、SHA256、包内 `SHA256SUMS`；
- 新增 `scripts/update.sh`：安装前备份旧版本，安装失败或重启失败自动恢复；更新完成后同步启动器图标并重启 patch管理器；
- 新增 `tests/update_check_test.sh` 覆盖版本比较、清单错误与非 HTTPS 地址拒绝。

### 0.1.63：行车播放新增「行驶中允许游戏」，前雾灯拆分为 3 个开关
- 「行车播放」页 `01` 改名为「剧场/视频/游戏 放行许可」，并在页面最后新增 `03 行驶中允许游戏` 独立开关：按 2026.26.300.12 固件改写 `libQtCarGUI.so.1.0.0` 4 处（游戏行驶状态、嵌入式游戏窗口、前屏 Arcade 入口驻车检查、乘客占用暂停），独立放行行驶中游戏；
- 「个性功能」页前雾灯拆分为 `03 前雾灯开关许可`、`04 前雾灯按钮显示`、`05 前雾灯车型检测` 三个独立开关，原 `04 个性喇叭` 顺延为 `06`，三项互不影响；
- 回归测试 `tests/theater_toggle.sh` 与 `tests/personal_toggle.sh` 同步扩展为 3 项 / 6 项开关校验。

### 0.1.62：首页新增删除挂载文件按钮
- 首页挂载状态每行新增红色「删除挂载文件」按钮：目标仍有本目录或其它来源挂载时，先调用取消挂载恢复原厂文件，取消挂载失败则中止删除；成功后删除 patch 目录内补丁文件并重新扫描状态。

### 0.1.61：侧栏新增进入维护模式，安装脚本自动启动注册
- 侧栏「其它服务重启」区在「重启车鱼视听服务」下方新增「进入维护模式」按钮：停止 QtCar，写入 `GUI_serviceMode` / `AMGUI_serviceMode` 后启动 QtCar 进入维护模式；
- `install.sh` 安装完成后默认自动执行 `start.sh` 与 `registerIcon.sh`，支持 `--no-start` 仅安装不启动；
- `scripts/probe.sh` 改名为 `scripts/status.sh`，`scripts/register.sh` 改名为 `scripts/registerIcon.sh`，相关引用同步更新；
- `tests/smoke.sh` 新增进入维护模式按钮点击测试。

### 0.1.60：系统功能新增「喷漆车间自定义车膜」
- 「系统功能」页新增 `03 喷漆车间自定义车膜` 开关：按 2026.26.300.12 固件修改 `libQtCarGUI.so.1.0.0` 3 处（`updateCopiedSkinBtns`、`onCachedFileChanged`、`onUsbAssetLoaded`），解除中国区拦截，恢复内部 `wraps` 与 U 盘 `Wraps` 自定义车膜按钮加载；
- 系统功能页多写入点项按实际涉及文件动态显示 `GUI / VAPI / QtCarServer` 数量，03 项重启提示仅提示重启 QtCar；
- 回归测试 `tests/sys_toggle.sh` 新增 03 项开启/关闭与 3 处字节校验。


## 界面

- 左侧深色侧栏：品牌标 + `Patch管理器` + 版本号，收起按钮（状态写 `~/sidebar.collapsed`，重启后保持），
  十个选项卡：**首页 / 个性功能（含个性喇叭总开关）/ 行车播放 / 辅助驾驶 / FSD控制权 / 驾驶动态 / 红绿灯和停车标志 / OTA屏蔽与弹窗 / 系统功能 / 关于**；下方「其它服务重启」提供重启 QtCar-vehicle、QtCar-carserver、车鱼视听服务以及「进入维护模式」按钮。
- 主区：页标题 + 「刷新状态」按钮（带旋转动画与 toast）、导语、「控制面板」（个性功能页为 3 个原有补丁开关 + 个性喇叭总开关 + 机器码回读）；首页为「挂载状态」卡片、
  「补丁说明」卡片（补丁作用 / 关键函数 / 涉及文件 / 适用固件等），页脚「原生能力 · 固件 …」。
- 交互：鼠标/触摸点按切页、收起侧栏、刷新；滚轮与拖拽滚动；键盘 ←/→ 切页、↑/↓ 滚动。

## 界面预览

| 首页 | 个性功能 |
| --- | --- |
| ![首页](docs/screenshots/home.png) | ![个性功能](docs/screenshots/personal.png) |

| 行车播放 | 辅助驾驶 |
| --- | --- |
| ![行车播放](docs/screenshots/theater.png) | ![辅助驾驶](docs/screenshots/autopilot.png) |

| FSD 控制权 | 系统功能 |
| --- | --- |
| ![FSD 控制权](docs/screenshots/fsd-control.png) | ![系统功能](docs/screenshots/system.png) |

![关于](docs/screenshots/about.png)

## 目录

```
src/            守护进程与外壳源码（C11）
  gl2d.[ch]     EGL/X11(或 pbuffer) + GLES2 2D 批渲染：圆角矩形/圆环/线条/纹理（SDF 抗锯齿）
  text.[ch]     FreeType 字形图集、UTF-8、中英混排自动换行（CJK 逐字、英文按单词）、伪粗体
  pngwrite.[ch] zlib 写 RGBA PNG（离屏截图用）
  app.h         App 状态、命中区 ID、页面数据结构
  ui.c          主题配色、侧栏/主区/卡片/toast 绘制、四页文案、欢迎动画开关绘制、指针与计时器
  personal_patch.[ch] 「个性功能」补丁配置（地址/机器码/文件路径，可自定义）与机器码读写
  ota_patch.[ch]     「OTA屏蔽与弹窗」4 处补丁配置、机器码读写与回读
  tls_patch.[ch]     「红绿灯和停车标志」9 处补丁配置（GUI + VAPI）与读写回读
  sys_patch.[ch]     「系统功能」配置变化不自动重启 + 远程摄像头访问（GUI/VAPI/QtCarServer 15 处）+ 喷漆车间自定义车膜（GUI 3 处）补丁配置与读写回读
  patch_mount.[ch]   扫描 patch 目录、推断目标系统路径并用 stat inode 判断 bind 挂载状态
  main.c        patchmanagerd：X11 窗口、unix socket 协议（OPEN/WAKE/PAUSE/CLOSE/PING）、事件循环、--shot
  shell.c       patchmanager-shell：--notify wake|pause、向守护进程 OPEN、断线自动重连、本地占位窗
webapp/tesla.patchmanager/   特斯拉 webapp 启动器包
  config                     由启动器 source：拦截 ./run，改为拉起 patchmanager-shell（不启 Chromium）
  webapp.json / webappLocData_*.json / icon_patchmanager.png / loading_patchmanager.png
scripts/        车机端 start.sh / stop.sh / registerIcon.sh / status.sh（统一启动/停止/注册/状态脚本）
install.sh      车机端安装/升级脚本（校验 SHA256SUMS，保留已有设置，默认自动启动并注册图标）
tests/smoke.sh  Xvfb 下的窗口级冒烟测试（真实窗口 + xdotool 点击 + 断线重连）
tests/touch_smoke.sh  虚拟触摸设备解析测试（FIFO 模拟 evdev 的 struct input_event，经 --touch-dev 喂给守护进程）
tests/personal_toggle.sh 个性功能开关读写测试（临时稀疏补丁文件，点开关后校验写入的机器码）
tests/ap_toggle.sh      辅助驾驶 4 个开关读写、写入点校验与未知机器码禁用测试
tests/fsd_ctrl_toggle.sh FSD控制权 12 个独立开关读写与未知机器码禁用测试
tests/ota_toggle.sh     OTA屏蔽与弹窗 4 个开关读写与未知机器码禁用测试
tests/sys_toggle.sh     系统功能 3 个开关读写、15 处远程摄像头 + 3 处喷漆车间车膜补丁校验与未知机器码禁用测试
tests/home_mount.sh    首页挂载状态测试（硬链接模拟 bind 挂载，渲染未挂载/部分挂载/全挂载三张图）
tools/gen_icons.py           生成图标
```

## 构建与预览（开发机）

依赖：`gcc make pkg-config libfreetype-dev libx11-dev libegl1-mesa-dev libgles2-mesa-dev zlib1g-dev python3-pil`，预览另需 `xvfb-run`。

```sh
make            # 生成 bin/patchmanagerd 与 bin/patchmanager-shell
make icons      # 重新生成 webapp 图标
make preview    # 离屏渲染十页：preview/home.png personal.png theater.png fsd.png fsdctrl.png drive.png tls.png ota.png sys.png about.png
make smoke      # Xvfb 真实窗口测试，截图在 preview/smoke/
sh tests/touch_smoke.sh   # 触摸事件解析测试（可选，截图在 preview/touch-smoke/）
sh tests/personal_toggle.sh # 个性功能开关读写测试（截图在 preview/personal-toggle/）
sh tests/ota_toggle.sh     # OTA屏蔽与弹窗开关测试（截图在 preview/ota-toggle/）
sh tests/sys_toggle.sh     # 系统功能开关测试（截图在 preview/sys-toggle/）
sh tests/home_mount.sh     # 首页挂载状态测试（截图在 preview/home-mount/）
make dist       # 打出 dist/patch-manager-<版本>.tar.gz 标准发布包
```

## 部署到车机（root，MCU（AMD））

```sh
# 1) 上传并解包 dist/patch-manager-0.1.4.tar.gz 到车机任意目录
sh patch-manager-0.1.4/install.sh      # 安装到 /var/wany/patchmanager，并自动启动守护进程、注册菜单图标（P 挡，屏幕黑约 10 秒）
# 仅安装、不自动启动和注册图标时：
# sh patch-manager-0.1.4/install.sh --no-start
```

脚本会自动依次执行 `scripts/start.sh` 与 `scripts/registerIcon.sh`；需要手动单独执行时：

```sh
sh /var/wany/patchmanager/scripts/start.sh     # 启动守护进程（二进制复制到 /run/wany/patchmanager）
sh /var/wany/patchmanager/scripts/registerIcon.sh  # 首次/车机重启后注册菜单图标（P 挡，屏幕黑约 10 秒）
```

之后在启动器里点「patch管理器」图标即可。`scripts/stop.sh` 结束程序；`scripts/status.sh` 只读状态检查（固件文件、运行目录、socket、日志）。

注意：`start.sh` 需在 `registerIcon.sh` 之前执行——`config` 只有在 `/run/wany/patchmanager/patchmanager-shell` 存在时才会接管 `./run`；
如果先点了图标发现还是空白，执行一次 `start.sh` 再重新打开即可。想临时回退到原生 Chromium 空白页，`touch /run/wany/patchmanager/use-chromium`。

## 后续加功能怎么做

1. `src/ui.c` 顶部四页的 `PageDef` 是页面数据（标题、副标题、图标、补丁说明 kv）。
2. 在 `HOT_PAGE_BASE + N` 范围内定义控件 ID，`draw_main()` 的「控制面板」里替换掉占位卡片，绘制开关/滑杆并 `hot_push(id, …)`。
3. 把点击逻辑写进 `pages_action(a, id)`（参考 `HOT_PERSONAL_SWITCH_BASE` → `personal_toggle()`），真实读写可按 `src/personal_patch.c` 的方式做。
4. `make preview` 看效果，`make smoke` 跑交互，`make dist` 出包。
