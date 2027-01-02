# patch管理器

特斯拉 MCU（AMD）车机（固件 `2026.26.300.12`）原生 webapp：**没有任何 HTML / Chromium**。
界面由 `patchmanagerd` 直接用 X11 + EGL + OpenGL ES 2.0 + FreeType 自绘（GPU 渲染），
`patchmanager-shell` 只是一个几十 KB 的薄壳，负责被特斯拉 webapp 启动器唤起并向守护进程要窗口，
整体采用守护进程 + 薄壳 + 启动器包的原生 webapp 架构。

当前版本 `0.1.70`：「关于/设置」页将「外观主题」「在线更新」「卸载 Patch管理器」上移到最上方；保留 0.1.69 的 EAP 双端补丁修复。

### 在线更新
- 更新入口：「关于」页 → 在线更新卡片 →「检查更新」/「立即更新」；
- 更新清单：优先从 jsDelivr CDN（`https://fastly.jsdelivr.net/gh/4328483/patch-manager@main/latest.json`）读取，支持 `gcore.jsdelivr.net`、`gh-proxy.com`、`ghproxy.net`、GitHub Raw 多源自动回退
- 安装包：GitHub Release 资产 `https://github.com/4328483/patch-manager/releases/download/vX.Y.Z/patch-manager-X.Y.Z.tar.gz`
- 更新脚本：`scripts/update.sh`，下载后校验大小、SHA256、包内 `SHA256SUMS`，安装前自动备份，失败自动回滚旧版本；
- 安装完成后同步启动器图标并重启 `patchmanagerd`，保留 `/var/wany/patchmanager/patch/` 等已有配置与补丁文件；
- 源码仓库：`https://github.com/4328483/patch-manager`。

### 0.1.70：「关于/设置」页操作卡片上移
- 将「外观主题」「在线更新」「卸载 Patch管理器」三张卡片移动到关于/设置页最上方，打开页面即可直接操作；品牌介绍、软件信息与功能说明排在其后。

### 0.1.69：修复 EAP Enhanced 回退（新增 libVehicleInterface 补丁）
- `01 开启EAP残血版（无自动泊车）` 在原有 `libQtCarVAPI.so.1.0.0` 5 处基础上新增 `libVehicleInterface.so.1.0.0` 1 处：`TypedDataValue<AutopilotDataValueDataHolder>::commitPendingValueNoLock`（偏移 `0x1337c0`）固定提交 `2`（Enhanced），覆盖 `QtCarServer`（`sdv` 实际读写进程）的 `VAPI_autopilot` / `VAPI_autopilotBase`；
- 补丁挂载列表与 factory hash 新增 `libVehicleInterface.so.1.0.0`。

### 0.1.68：系统功能精简并新增「开启EAP残血版」，前雾灯开关合并
- 「辅助驾驶」页新增 `01 开启EAP残血版（无自动泊车）` 开关：按 2026.26.300.12 固件修改 `libQtCarVAPI.so.1.0.0` 5 处（`0x5e35b0` 提交函数跳转至 `0x786443` 代码空洞），对 `VAPI_autopilot` 与 `VAPI_autopilotBase` 都把提交的枚举值固定为 `2`（Enhanced）；原辅助驾驶 01~04 顺延为 02~05；
- 删除原 `04~08` 五个 AHLB / `UI_ahlbEnable` 自动远光测试开关，系统功能页总项数调整为 3 项；
- 「个性功能」页将原 3 个前雾灯独立开关合并为 `03 前雾灯开关`（同时写入/恢复许可、按钮显示、车型检测 3 处），原 `04 个性喇叭` 顺延为 `04`，页面由 6 项精简为 4 项；关于/设置页功能概览同步更新。

### 0.1.67：系统功能新增 5 个 AHLB 自动远光测试开关
- 「系统功能」页新增 `04 AHLB GUI 使能恒开`、`05 AHLB GUI 能力判断放行`、`06 AHLB VAPI 使能恒开`、`07 AHLB VAPI 能力判断放行`、`08 AHLB 报文位强制开启` 五个独立开关，按 2026.26.300.12 固件分别写入 `libQtCarGUI.so.1.0.0` / `libQtCarVAPI.so.1.0.0`；
- 每个开关独立读写与回读校验，可逐项开启测试并恢复原厂机器码；
- 系统功能页总项数扩展为 8 项，关于页功能概览同步更新。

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

### 0.1.59：修复系统功能页补丁文件名并统一平台称呼
- 修复「系统功能」页 4 个补丁文件状态行重复显示 `QtCarServer.patch` 的问题，改为逐个文件取路径并立即提取文件名；
- 平台称呼统一为 `MCU（AMD）`，界面与文档不再混用 MCU2 / MCU3 / HW3 AMD；
- 移除参考项目名称与参考包说明。

### 0.1.58：更新「关于」页面说明
- 在「关于」页面顶部补充：不修改任何系统文件，重启即可还原原厂系统；
- 补充适用性说明：已在 MCU（AMD）2026.26.300.12 车型上成功使用，HW4 车型请自行测试。

### 0.1.57：个性喇叭并入 personal_patch 模块
- `personal_patch` 扩展为 4 个开关，第 04 项为「个性喇叭」（8 处写入点，支持 2 字节项），`PERSONAL_MAX_WRITES` 调整为 8；
- 删除 `src/horn_patch.c`、`src/horn_patch.h` 及 `HornPatches` / `HOT_HORN_SWITCH_BASE` 等引用，个性功能页统一由 `personal_patch` 绘制与切换；
- 回归测试 `tests/horn_toggle.sh` 并入 `tests/personal_toggle.sh`，覆盖 4 项开关及个性喇叭 8 处读写、恢复与未知机器码禁用；
- 更新「关于」页面内容（简介、功能概览与使用提示）。

### 0.1.56：新增「FSD控制权」12 个独立开关
- 侧栏新增「FSD控制权」页面，接入 2026.26.300.12 固件的 12 个 FSD 判断函数补丁（`VehicleUtils` 9 个 + `DasUtils` 3 个）；
- 每个函数一个独立开关（01~12），每个开关只写入/恢复 `libQtCarGUI.so.1.0.0` + `libQtCarVAPI.so.1.0.0` 各 1 处，共 24 处，入口统一为 `b001c39090`；
- 「辅助驾驶」页移除重复的「显示 FSD 按钮」项，剩余 4 项重编号为 01~04；
- 模块重命名：`fsd_patch` → `ap_patch`，`welcome_patch` → `personal_patch`；测试脚本同步更名为 `ap_toggle.sh` / `personal_toggle.sh`，并新增 `fsd_ctrl_toggle.sh`。

### 0.1.55：系统功能新增「远程摄像头访问」
- 「系统功能」页新增 `02 远程摄像头访问` 开关：按 2026.26.300.12 固件同时写入 `libQtCarGUI.so.1.0.0`（5 处）、`libQtCarVAPI.so.1.0.0`（5 处）、`QtCarServer`（5 处），共 15 处；
- 解除 CN 地区排除并放行摄像头相关能力判断，写入失败时自动回滚已修改的点；
- 「系统功能」页顶部逐文件显示 `libQtCarUtils.so.1.0.0`、`libQtCarGUI.so.1.0.0`、`libQtCarVAPI.so.1.0.0`、`QtCarServer` 四个补丁文件的挂载状态；
- 首页缺失文件列表与一键复制新增 `QtCarServer`，并补充其原厂 SHA256 基准；
- 功能页文件状态数组扩展为每页最多 4 个补丁文件。

### 0.1.54：新增「关于」页面
- 侧栏新增「关于」页面，展示 Patch管理器 简介、版本、作者、适用固件、渲染架构、补丁目录与日志路径；
- 提供 8 个页面的功能概览与使用提示。

### 0.1.53：首页补丁编号改为醒目徽章
- 首页挂载状态列表的编号由普通小字改为蓝色圆角徽章 + 白色加粗数字（01、02…）。

### 0.1.52：挂载全部切换为卸载全部、增加补丁编号并精简页面底部
- 删除各补丁功能页卡片底部的「开关只改写补丁文件…」提示文字及页面底部「原生能力 · 固件 …」页脚栏；
- 侧栏左下角固件号与作者文字居中显示，字号加大、颜色提亮；
- 首页挂载卡片右上角按钮在全部补丁已挂载时变为「卸载全部」，点击卸载全部补丁并恢复原厂文件；未全部挂载时仍为「挂载全部」；
- 首页挂载状态列表每个补丁文件前加入两位编号（01、02…）。

### 0.1.51：恢复 .patch 后缀、修复来源路径溢出并新增挂载全部
- 首页挂载卡片右上角新增「挂载全部」按钮：一键挂载本目录所有未生效且目标存在的补丁文件，被其它来源占用的项自动按覆盖挂载处理；
- 功能页补丁文件名显示完整文件名并保留 `.patch` 后缀，多文件页也按实际解析路径显示；
- 首页「其它来源」挂载项的「来源：路径」改用整行宽度并动态计算行高，长路径换行不会溢出或遮挡下一项。

### 0.1.50：补丁文件只显示文件名并按文件分别显示状态
- 功能页顶部不再显示完整路径，只显示补丁文件名（去掉目录与 `.patch` 后缀）；
- 单文件页在文件名后直接显示挂载状态；
- 多文件页面（行车播放、辅助驾驶、红绿灯和停车标志）每个补丁文件单独一行显示文件名，并在每个文件名后分别显示对应状态（已挂载绿色 ✅、不存在红色 ❌、已存在但未挂载提示「已存在但未挂载，修改不会生效」）。

### 0.1.49：补丁文件状态标记与缺失文件跳过读取
- 各功能页在补丁文件路径后显示状态：已挂载显示绿色 ✅，文件不存在显示红色 ❌，已存在但未挂载显示黄色警告「已存在但未挂载，修改不会生效」；
- 多文件页面同时检查所涉及的全部补丁文件，切换页面或点击「刷新状态」时重新检测；
- 各页面读取补丁前先判断补丁文件是否存在，文件缺失时直接跳过读取，开关置灰并显示「补丁文件不存在」；
- 侧栏按钮「重启车鱼服务」更名为「重启车鱼视听服务」。

### 0.1.48：重启 QtCar 顺带重启 qtcar-vehicle
- 点击右上角「重启 QtCar」时，同一条后台命令先重启 `qtcar-vehicle`，再重启 `qtcar`；
- 提示文案同步改为“正在重启 QtCar 与 qtcar-vehicle，中控约 10 秒后恢复…”。
- 修复「行车播放」错误信息格式截断警告，编译 0 warning。

### 0.1.47：个性喇叭并入个性功能、行车播放合并与页脚作者
- 个性喇叭总开关作为第 04 行并入「个性功能」同一张卡片，紧接前雾灯开关下方；移除独立卡片，页头统计改为 `已开启 x / 4`；
- 「行车播放」原 01~12 合并为 `01 剧场与视频放行`，原 13 重编号为 `02 车鱼视听放行`（仍写独立 ChromiumWebAppAdapter 补丁文件）；
- 侧栏左下角改为显示固件号 `2026.26.300.12`，下一行显示 `作者：悦哥`；
- 补充根目录 `CHANGELOG.md` 并在每次编译时维护。
### 0.1.46：个性喇叭合并总开关、移入个性功能并缩小图标
- 「个性喇叭」原 8 个独立开关合并为 1 个总开关（同一写入/回读校验流程），并移入「个性功能」页；删除独立侧栏页，后续页索引依次前移；
- 调整启动器图标 `icon_patchmanager.png` 与按钮图 `loading_patchmanager.png` 的内部图案占比（0.70→0.58、0.80→0.68），画布尺寸保持不变；
### 0.1.45：适配固件 2026.26.300.12
- 按 2026.26.300.12 新库重新定位全部 59 处补丁偏移与原厂机器码（libQtCarGUI / libQtCarVAPI / libQtCarUtils / ChromiumWebAppAdapter）；
- 智能召唤距离补丁按新结构字段重写（+0x18 / +0x1c），自动泊车与行车播放补丁同步新指令；
- OTA 补丁定义新增每项独立长度，02 项改为 3 字节（`xor edx,edx; nop`）；
- 更新原厂 SHA256 基准与界面固件号，回归测试和预览样例同步到新偏移。

### 0.1.44：移除安全带伪装进程并修正自动泊车项文案
- 删除 `src/seatbelt_spoof.c`、`bin/seatbelt-spoof` 构建/打包/复制/清理逻辑；
- 移除 `FsdPatchDef.needs_seatbelt_spoof` 字段、`fsd_seatbelt_spoof_*` 接口、`patchmanagerd` 启动/退出同步调用，以及 `start.sh`/`stop.sh`/`tests/fsd_toggle.sh` 中对 `seatbelt-spoof` 的处理与断言；
- 辅助驾驶第 03 项标题改为 `解除界面限制（AP 仍需真实系带）`，说明明确仅解除 GUI 自动泊车门控、AP 仍判定真实安全带（需系好或插安全插片）；页面导语与要点同步修正；
- 保留 GUI 5 处门控放行补丁，不再发送任何安全带伪装报文。

### 0.1.41：提取公共补丁读写模块
- 新增 `src/common/patch_io.c/.h`：统一提供 `patch_parse_hex / patch_format_hex / patch_read_hex / patch_write_block / patch_code_state`；
- `welcome/ota/horn/drive/fsd/sys/theater/tls` 八个补丁模块删除各自的 `hexval`、`parse_hex*` 与重复的 `pread/pwrite/回读状态` 代码，统一改走公共模块；
- `Makefile` 纳入 `src/common/patch_io.c`，六个页面开关回归测试全部通过。

### 0.1.40：提取公共补丁路径模块
- 新增 `src/common/patch_path.c/.h`：
  - `patch_path_gui()`：统一解析 `libQtCarGUI.so.1.0.0` 补丁文件（支持 `PATCHMANAGER_PATCH_FILE`、`PATCHMANAGER_PATCH_DIR`、`.patch`/无后缀兼容）；
  - `patch_path_named(env_name, file_name)`：供 VAPI / Utils / ChromiumWebAppAdapter 等补丁文件复用。
- `welcome_patch.c` 不再定义 `welcome_patch_path()`，`drive/fsd/horn/ota/theater/tls/sys/ui` 全部改为调用公共路径模块；
- `Makefile` 纳入 `src/common/patch_path.c` 并支持子目录对象文件；各补丁页回归测试通过。

### 0.1.39：安全带伪装进程绑定改为顺序无关
- `FsdPatchDef` 新增 `needs_seatbelt_spoof` 标记，仅「自动泊车不检测安全带」项置 1；
- 开关写入后与 `patchmanagerd` 启动恢复时都按该标记查找对应项，调整辅助驾驶页顺序/编号/改名后仍能正确启停 `seatbelt-spoof`。

### 0.1.38：自动泊车不检测安全带配套安全带伪装进程
- 新增原生小进程 `bin/seatbelt-spoof`（随 `patchmanagerd` 打包与启停）：
  - `CAP_NET_RAW` 监听网关 `192.168.90.102 -> 255.255.255.255:1234` 的 10 字节 ETH CAN 报文，缓存 `VCFRONT_vehicleStatus(0x3a1)` 与 `VCLEFT_restraintStatus(0x747)` 原始数据；
  - 改写驾驶员安全带字段（`driverBuckleStatus=1`、`driverUnbuckled=0`、`frontBuckleStatus=1`），递增高 4 位计数器并按 `VehicleUtils::calculateChecksum` 重算 byte7 校验和；
  - 同时监听 `DAS_status(0x399)` 的 `DAS_autoparkReady` 与 `DAS_warningMatrix3(0x43a)` 的 `DAS_w211_accNoSeatBelt`（byte2 bit2）；
  - 以 `auto` 模式轮询探测 `gw4321`（192.168.90.102:4321，`(8<<11)|ID` 头）/ `bc4321`（.255:4321）/ `bc1234`（.255:1234），发现 `DAS_autoparkReady=1` 或 AP 无安全带警告位被清除后锁定通道；
  - 可用 `/run/wany/patchmanager/seatbelt-spoof.mode` 覆盖模式，日志在 `seatbelt-spoof.log`，pid 在 `seatbelt-spoof.pid`。
- `辅助驾驶`页第 3 项开关开启/关闭时同步启动/停止 `seatbelt-spoof`；`patchmanagerd` 启动/退出时按补丁状态恢复/清理；
- `start.sh` 复制 `seatbelt-spoof` 到运行目录，`stop.sh` 退出时同步清理；
- `tests/fsd_toggle.sh` 覆盖第 3 项开启后辅助进程启动、关闭后退出。

### 0.1.37：辅助驾驶页新增「自动泊车不检测安全带」
- 新增第 3 个开关 `03 自动泊车不检测安全带`，一次写入 `libQtCarGUI.so.1.0.0` 四处门控：
  - `28527268`（`0x1b34aa4`）`AutoparkManager::isAutoparkAvailable`：`74a1` → `9090`
  - `28527594`（`0x1b34bea`）`AutoparkManager::isAutoUnparkAvailable`：`7524` → `eb24`
  - `28531568`（`0x1b35b70`）`AutoparkManager::statusChanged`：`746e` → `9090`
  - `28600506`（`0x1b468ba`）`AutoparkControlsView::statusChanged`：`0f85b0020000` → `e9b102000090`
- 开启后跳过 `DAS_autoparkReady` 门控，未系安全带时也显示自动泊车开始入口；仍建议在安全条件下使用。
- 版本号同步为 `0.1.37`，`tests/fsd_toggle.sh` 覆盖 3 个开关与未知机器码场景。

### 0.1.36：智能召唤距离四写点与辅助驾驶页文案
- 「智能召唤距离 1000m」新增 2 处 GUI 输出端强制写入，固定为 `1000.0`：
  - `39123681`（`0x254FAE1`）`GUI_smartSummonLeashTravelMeters`
  - `39123733`（`0x254FB15`）`GUI_smartSummonLeashProximityMeters`
  - 原 Type14 两处输入字段保留，共 4 处写入/恢复。
- 辅助驾驶页导语、底部提示与开关 toast 的重启提示改为「需要重启 QtCar 生效」。
- FSD 控制权项：第一行改为「显示FSD按钮」，第二行改为原第一行 `VehicleUtils::hasFSDControl`。
- `tests/fsd_toggle.sh` 覆盖四处同时写入与恢复。

### 0.1.35：辅助驾驶重启提示与「重启车鱼服务」按钮
- 「辅助驾驶」页导语、底部提示与开关 toast 改为明确提示「修改后需要重启 qtcar-vehicle 生效」。
- 侧栏「其它服务重启」新增第三个按钮「重启车鱼服务」：
  - 将 `/opt/games/run/chromium/config.active` 切回 `/usr/tesla/UI/assets/web-apps/tesla.vohico`；
  - 对 `chromium-webapp-adapter`、`chromium-input`、`chromium` 依次执行 `sv up` 后 `sv restart`，由车鱼接管屏幕（本窗口随之关闭）。
  - 支持 `PATCHMANAGER_RESTART_CHEYU_CMD` 覆盖命令，`tests/smoke.sh` 覆盖按钮触发。
- `tests/smoke.sh` 增加侧栏第三个按钮测试；版本号同步为 `0.1.35`。

### 0.1.34：调整「个性功能」页顺序、编号与文案
- 开关顺序调整为：`01 副驾驶出风口关闭`、`02 车辆欢迎动画`（原副驾出风口为 14 号、欢迎动画为 01 号）。
- `副驾驶出风口关闭`：第一行改为 `副驾驶出风口关闭`，原第一行 `VehicleUtils::supportsVentShutoff` 替换到第二行，第三行改为 `空调界面出现副驾出风开关`。
- `车辆欢迎动画`：标题由 `放开车辆欢迎动画播放限制` 改为 `车辆欢迎动画`，第三行改为 `开启后 车辆 - 显示 - 动画标识 - 开关可见`。
- `tests/welcome_toggle.sh` 按新顺序同步校验两处机器码写入/恢复。

### 0.1.33：「辅助驾驶」页新增智能召唤距离 1000m 补丁
- 侧栏页面「FSD控制权」改名为「辅助驾驶」（页面索引仍为 4），原有 P03 开关保留。
- 新增第 2 个开关 `02 智能召唤距离 1000m`，一次写入 `libQtCarGUI.so.1.0.0` 两处 18 字节指令：
  - `39137981`（`0x25532BD`）`Type14 +0x24`：`c5f857c06685c90f8566010000c5fa114324` → `c7432400007a449090909090909090909090`
  - `39138013`（`0x25532DD`）`Type14 +0x28`：`c5f857c06685c90f8536010000c5fa114328` → `c7432800007a449090909090909090909090`
  - 两处 float 改写为 `1000.0f`，下游对应 `GUI_smartSummonLeashTravelMeters` / `GUI_smartSummonLeashProximityMeters`。
- `FsdPatchDef` 扩展为支持单开关多写入点，`tests/fsd_toggle.sh` 覆盖 2 个开关的开启/恢复与未知机器码禁用。

### 0.1.32：新增「系统功能」页（配置变化后不自动重启）
- 侧栏末尾新增「系统功能」页（页面索引 8），页面总数 9 个；侧栏「其它服务重启」区随之下移。
- 针对 `libQtCarUtils.so.1.0.0` 提供 1 个行式开关：
  - `19` `配置变化后不自动重启` @ `2767555`（`0x2A3AC3`）：`e8f8f1e0ff` → `b801000000`
  - 原指令为 `call ConfigBoolValue::value()`，改为 `mov eax,1` 后强制进入「Suppressing restart of …」分支，不再调用 `QCoreApplication::quit()` 重启 GUI。
- 支持 `PATCHMANAGER_UTILS_PATCH_FILE` 或 patch 目录下 `libQtCarUtils.so.1.0.0(.patch)`；读取 / 写入 / 回读，未知机器码置灰禁用。
- 新增 `tests/sys_toggle.sh` 覆盖开启、关闭与未知机器码场景；`tests/smoke.sh` 同步更新侧栏重启按钮坐标。

### 0.1.31：新增「红绿灯和停车标志」页（P07：GUI 4 + VAPI 5）
- 侧栏新增第 7 个功能页「红绿灯和停车标志」（页面索引 6，原 OTA 页顺延为 7），共 8 页：首页 / 个性功能 / 个性喇叭 / 行车播放 / FSD控制权 / 驾驶动态 / 红绿灯和停车标志 / OTA屏蔽与弹窗。
- 针对 `libQtCarGUI.so.1.0.0`（4 项）提供：
  - `24` `TLSSC::hasFSDStopsControl` @ `59414704`：`55534883ec28` → `b001c3909090`
  - `25` `TLSSC::isFSDStopsControlAllowed` @ `59494352`：`4883ec08` → `b001c390`
  - `26` `TLSSC::isStopsLocationApproved` @ `59494288`：`4883ec08` → `b001c390`
  - `27` `TLSSC::hasFSDStopsMaps` @ `59415216`：`55534883ec28` → `b001c3909090`
- 针对 `libQtCarVAPI.so.1.0.0`（5 项，支持 `PATCHMANAGER_VAPI_PATCH_FILE` 或 patch 目录下同名补丁文件）提供：
  - `28` `TLSSC::isStopsApprovedCountryCode` @ `6441088`：`415455534883ec20` → `b001c39090909090`
  - `29` `TLSSC::hasFSDStopsControl` @ `6441264`：`55534883ec28` → `b001c3909090`
  - `30` `TLSSC::hasFSDStopsMaps` @ `6441776`：`55534883ec28` → `b001c3909090`
  - `31` `TLSSC::isStopsLocationApproved` @ `6520848`：`4883ec08` → `b001c390`
  - `32` `TLSSC::isFSDStopsControlAllowed` @ `6520912`：`4883ec08` → `b001c390`
- 每项按所属文件独立读取 / 写入 / 回读，未知机器码置灰禁用；新增 `tests/tls_toggle.sh`，并同步更新侧栏重启按钮坐标相关测试。

### 0.1.30：修复提示框文字排版
- 轻提示（toast）改为在右侧主内容区内居中，宽度超出时自动换行并增高，不再跨到左侧栏覆盖底部版本文字，也不会贴边裁切。
- 提示显示期间主区页脚暂时让位，避免提示框压住一半页脚文字造成错位观感。

### 0.1.29：新增「驾驶动态」页（P06 + P10）
- 侧栏新增第 6 个功能页「驾驶动态」（页面索引 5，原 OTA 页顺延为 6），共 7 页：首页 / 个性功能 / 个性喇叭 / 行车播放 / FSD控制权 / 驾驶动态 / OTA屏蔽与弹窗。
- 针对 `libQtCarGUI.so.1.0.0` 提供 3 个行式开关：
  - `23` `VehicleUtils::hasTractionControlSlider` @ `59480576`：`e9db05adfd` → `b001c39090`（P06 牵引力控制滑块）
  - `36` `switchLabels（强制进性能分支）` @ `36263927`：`0f8593000000` → `e99400000090`（P10 加速模式多档位）
  - `37` `switchLabels（强制出三档）` @ `36264120`：`7579` → `eb79`（P10 加速模式多档位）
- 支持读取 / 写入 / 回读与未知机器码置灰禁用；新增 `tests/drive_toggle.sh` 覆盖 3 项读写与未知值场景。
- 侧栏「其它服务重启」按钮随页面数下移，相关测试坐标同步更新。

### 0.1.28：「欢迎动画」改名「个性功能」，接入 P04 副驾出风口关闭
- 侧栏第 2 页「欢迎动画」改名为「个性功能」，页面标题同步修改；补齐欢迎动画与 P04 两个补丁开关。
- 新增第 2 行开关：
  - `14` `VehicleUtils::supportsVentShutoff` @ `59474672`：`e96b31adfd` → `b001c39090`（`libQtCarGUI.so.1.0.0`，5 字节；空调界面出现副驾出风开关）
- 每行独立读取/写入/回读，显示当前机器码与原厂/补丁值；未知机器码置灰禁用。顶部汇总改为「已开启 N / 2」。
- `tests/welcome_toggle.sh` 扩展为双开关验证（59477280 与 59474672 各自读写与未知值禁用），测试截图位于 `preview/welcome-toggle/`。

### 0.1.27：新增「FSD控制权」页（P03）
- 侧栏新增第 5 个功能页「FSD控制权」（页面索引 4，原 OTA 页顺延为 5），共 6 个页面：首页 / 欢迎动画 / 个性喇叭 / 行车播放 / FSD控制权 / OTA屏蔽与弹窗。
- 针对 `libQtCarGUI.so.1.0.0` 提供 1 个行式开关（序号 `01`）：
  - `01` `VehicleUtils::hasFSDControl` @ `59517760`：`415741564155` → `b801000000c3`（入口返回 1，控制 → Autopilot 出现 FSD 相关开关）
- 支持实际读取/写入/回读与未知机器码置灰禁用；新增 `tests/fsd_toggle.sh` 覆盖开/关与未知机器码场景。

### 0.1.26：P02 改写到独立的 ChromiumWebAppAdapter 补丁文件
- 「行车播放」页第 13 项（序号 `34`）改为读写 `/var/wany/patchmanager/patch/ChromiumWebAppAdapter`（优先 `.patch`，也可用 `PATCHMANAGER_CHROMIUM_PATCH_FILE` 覆盖），不再写入 `libQtCarGUI.so.1.0.0`。
- 页面顶部补丁文件显示为 `libQtCarGUI.so.1.0.0 · ChromiumWebAppAdapter`；每项按所属文件读取/写入/回读，未知机器码仍置灰禁用。
- 首页原厂基准表补充 `ChromiumWebAppAdapter` 的 SHA-256（`8db9aefa...0e80`）。
- `tests/theater_toggle.sh` 使用两份独立补丁文件，验证 12 项写入 `libQtCarGUI`、第 13 项只写入 `ChromiumWebAppAdapter`。

### 0.1.25：合并 P02 车鱼行车播放并改名「行车播放」
- 原「剧场行车播放」页改名为「行车播放」，接入 P02 车鱼行车播放（`ChromiumWebAppAdapter` 挡位闸门，`libQtCarGUI.so.1.0.0`）：
  - `34` `ChromiumWebAppAdapter 挡位闸门` @ `3673325`：`400f94c6` → `40b60190`（D 挡打开车鱼视听可正常出画面）
- 删除侧栏原「车鱼行车播放」占位页，页面减少为 5 个：首页 / 欢迎动画 / 个性喇叭 / 行车播放 / OTA屏蔽与弹窗；OTA 页索引随之变为 4。
- 「行车播放」页共 13 个开关（P01 剧场 12 项 + P02 车鱼 1 项），测试 `tests/theater_toggle.sh` 同步覆盖 13 项读写与未知机器码禁用。

### 0.1.24：剧场行车播放页接入 P01 全档视频全屏 12 个补丁开关
- 「剧场行车播放」页从占位改为行式开关，针对 `libQtCarGUI.so.1.0.0` 提供 12 个独立开关（序号 02~13）：
  - `02` `VehicleUtils::theaterModeAllowed` @ `59403488`：`555348` → `b001c3`
  - `03` `TheaterManager::theaterAllowed(int)` @ `39005104`：`415455` → `b001c3`
  - `04` `VideoManager::allowVideoPlaybackInAllGears` @ `43419904`：`488d3d` → `b001c3`
  - `05` `VideoManager::allowVideoAppWindowsInAllGears（车鱼闸门）` @ `43419920`：`488d3d09410802e944eaa1fe` → `b001c3909090909090909090`
  - `06` `VideoManager::isVideoAllowedFront` @ `43420400`：`41545553` → `b001c390`
  - `07` `VideoManager::isVideoAllowedRear` @ `43419936`：`41554154` → `b001c390`
  - `08` `TheaterManager::startTheater（不清前屏放行位）` @ `39051295`：`4183e7fe` → `90909090`
  - `09` `TheaterManager::videoAllowedChanged（整函数 ret）` @ `39031440`：`4157` → `c390`
  - `10` `AppWindow::allowInReverse（R 挡不关剧场）` @ `37973424`：`0fb68776080000c3` → `b001c39090909090`
  - `11` `VehicleUtils::fullscreenAppsInGearAllowed（D 挡可全屏）` @ `59403856`：`488d3da9d71c01e90405aefd` → `b001c3909090909090909090`
  - `12` `ChromiumDbusSettingsManager::updateVideoEnabled 入口` @ `43398389`：`4088771a` → `c6471a01`
  - `13` `ChromiumDbusSettingsManager::updateVideoEnabled 细算段` @ `43398489`：`c1ed1f` → `6a015d`
- 支持 2~13 字节不等长机器码读写与回读；长函数名使用 15px 标题、机器码行使用紧凑格式，避免顶到右侧开关。
- 新增回归测试 `tests/theater_toggle.sh`，覆盖 12 项开关读写与未知机器码禁用。

### 0.1.23：个性喇叭页接入 8 个补丁开关
- 「个性喇叭」页从占位改为行式开关，针对 `libQtCarGUI.so.1.0.0` 提供 8 个独立开关：
  - `15` `updateButtonStates` 驻车判定 #1 @ `39653826`：`e89953e0fe` → `b001909090`
  - `16` `updateButtonStates` 驻车判定 #2 @ `39653963`：`e81053e0fe` → `b001909090`
  - `17` `updateButtonStates` 驻车判定 #3 @ `39653985`：`e8fa52e0fe` → `b001909090`
  - `18` `updateButtonStates` 驻车判定 #4 @ `39654261`：`e8e651e0fe` → `b001909090`
  - `19` `externalSpeakerStateChanged` 驻车判定 @ `39655256`：`e8034ee0fe` → `b001909090`
  - `20` 自定义行人警示音开关 许可 @ `39655509`：`e866f6defe` → `b001909090`
  - `21` 换档回调 跳过「行驶档停声」分支 @ `39641170`（2 字节）：`756c` → `9090`
  - `22` 换档回调 `isCarParked` @ `39641184`：`e8fb84e0fe` → `b001909090`
- 每行显示当前读取机器码、原厂值/补丁值/未知值、偏移与原厂→补丁机器码；未知机器码自动置灰禁用不覆盖原文件。
- 回归测试覆盖 8 项开关读写与 2 字节项处理（后续已并入 `tests/personal_toggle.sh`）。

### 0.1.22：服务重启结果显示与更醒目的 toast
- 「重启 qtcar-vehicle」「重启 qtcar-carserver」点击后轮询 `/sbin/sv status` 对比旧 pid：新 pid 拉起后提示绿色「xxx 重启成功」；8 秒内未恢复提示红色「xxx 重启失败（服务未恢复）」。
- toast 提示放大加粗：高度 42→64px、字号 13→16 加粗，增加彩色描边、左侧色条与大号状态图标（成功绿 / 进行中橙 / 失败红）。
- 测试可用 `PATCHMANAGER_SV_STATUS_CMD` 覆盖状态查询命令；`tests/smoke.sh` 同步验证成功提示。

### 0.1.21：新增重启 qtcar-vehicle / qtcar-carserver 按钮
- 左侧栏导航下方新增「其它服务重启」分组，提供「重启 qtcar-vehicle」「重启 qtcar-carserver」两个大按钮（电源图标 + 按下反馈）。
- 分别后台执行 `/sbin/sv restart /service/qtcar-vehicle` 与 `/sbin/sv restart /service/qtcar-carserver`，不重启 QtCar 与 patchmanagerd。
- 测试可用环境变量 `PATCHMANAGER_RESTART_VEHICLE_CMD`、`PATCHMANAGER_RESTART_CARSERVER_CMD` 覆盖命令；`tests/smoke.sh` 同步验证点击与 toast。

### 0.1.20：精简页面标题，欢迎动画页统一为行式布局
- 去掉功能页上方的「控制面板」分组标题和下方「补丁说明」卡片。
- 欢迎动画页改为与 OTA 页一致：顶部补丁文件与「已开启 N / 1」，行内显示标题、函数、说明、当前读取机器码、偏移及原厂/补丁机器码，右侧开关与状态。

### 0.1.19：侧栏版本号与适用平台位置调整
- 左上角「Patch管理器」标题下方显示 `v0.1.19`（不显示「版本」二字）。
- 左下角改为显示「适用于 HW3 AMD 2026.2.11」，侧栏收起时显示 `HW3`。

### 0.1.18：侧栏品牌与版本号调整
- 左上角标题由「patch管理器」改为「Patch管理器」，并移除下方「TESLA INFOZ」副标题。
- 左下角原「离线预览 · 适用 HW3 AMD / 固件 xxx」状态改为显示当前 app 版本号（`版本 v0.1.18`）；侧栏收起时居中显示 `v0.1.18`。

### 0.1.17：修复 OTA 页面文字挤压
- 按 1.40 倍字体缩放重新设置行高（108→172px）和 5 行文字的垂直间距（标题、函数、说明、当前读取、偏移信息），避免多行文字挤在一起。

### 0.1.16：OTA 页面显示实际读取值
- 「OTA屏蔽与弹窗」每行新增「当前读取：xxxxxxxx」一行，直接显示从补丁文件对应偏移读出的 8 位十六进制机器码，并标注「原厂值 / 补丁值 / 未知值」；读取失败时显示错误原因。

### 0.1.15：新增「OTA屏蔽与弹窗」页
- 侧栏新增第 6 个页面「OTA屏蔽与弹窗」，针对 `libQtCarGUI.so.1.0.0` 提供 4 个独立开关（整行可点，带状态回读与置灰禁用）：
  - `12` `SoftwareInstallPopup::canUpdate()` @ 偏移 `31605712`：`41545553` → `31c0c390`（返回 0，拒绝 OTA 更新）
  - `5a` `ScheduleStatusBarItem::updateAvailableChanged()` @ 偏移 `32086263`：`400f95c6` → `31f69090`（状态强制为 0）
  - `5b` `SoftwareUpdateStatusItem::updateIcon()` @ 偏移 `44723273`：`400f9fc6` → `31f69090`（图标状态强制为 0）
  - `5c` `SoftwareUpdateManager::gearChanged()` @ 偏移 `34989152`：`41545531` → `c3909090`（整函数直接返回）
- 每个开关独立读写对应偏移的 4 字节机器码；读到未知字节或读取失败时开关置灰禁用，点击只提示不写文件。
- 顶部汇总显示「已开启 N / 4」；切页或点「刷新状态」会重新读取全部 4 项。
- 新增回归测试 `tests/ota_toggle.sh`，覆盖 4 项开关开启/关闭与未知机器码禁用。

### 0.1.14：覆盖挂载真正替换其它来源，卸载后不再残留其它来源
- 「覆盖挂载」：先卸载目标上所有其它来源挂载层（如 `/var/car-menu/libGUI.patch`），再把本目录补丁 bind 挂上去；失败时尽量恢复原来源。
- 「卸载」：无论是本目录挂载还是「其它来源」行，都循环卸载目标上的全部挂载层（`patch_mount_unbind_all`），恢复原厂文件，界面变为「未挂载」，不再出现卸载一次后又回到「其它来源」的情况。
- 界面提示同步说明新的覆盖/卸载行为。

### 0.1.13：修复覆盖挂载状态识别 + 按钮放大与按下反馈
- 修复「覆盖挂载没用」：车机上覆盖后的 mount id 可能比下层 `/var/car-menu` 挂载更小（实测 wany 的 563 叠在 car-menu 的 601 上方），旧逻辑按 mount id 最大取顶层，误把下层当顶层，界面一直显示「其它来源」。现在优先用目标文件与补丁文件 `st_dev+st_ino` 相同判定「已挂载」，mountinfo 顶层改为按条目出现顺序取最后一条。
- 首页行内「挂载 / 覆盖挂载 / 卸载」按钮高度由 36px 放大到 52px、字号 13→15、圆角与内边距同步加大；顶部「刷新状态 / 重启 QtCar」按钮高度 38→44px、字号 13→14。
- 所有操作按钮新增按下反馈：按下时底色明显加深/描边加粗、文字下沉 1~2px；松开后照常弹出结果 toast。
- 挂载/卸载操作写入 `/run/wany/patchmanager/log`，便于排查。

### 0.1.12：修复欢迎动画找不到补丁文件
- 欢迎动画默认优先读取 `/var/wany/patchmanager/patch/libQtCarGUI.so.1.0.0.patch`；若该文件不存在，自动回退读取 `/var/wany/patchmanager/patch/libQtCarGUI.so.1.0.0`（车机 patch 目录实际使用的文件名），读写都走找到的文件。
- 补丁文件打开失败时在错误提示中带上实际访问的路径，便于排查。
- 仍可用环境变量 `PATCHMANAGER_PATCH_FILE` 强制指定测试路径。

### 0.1.11：修复挂载后重启 QtCar 卡住（noexec / 权限 644）
- 根因：`/var` 分区挂载选项带 `noexec`，`mount --bind /var/wany/patchmanager/patch/QtCar /usr/tesla/UI/bin/QtCar` 会继承 `noexec`；同时补丁目录里的 `QtCar` 权限是 `644`，没有执行位。重启 QtCar 时 minijail `execve(/usr/tesla/UI/bin/QtCar)` 返回 `Permission denied`（子进程状态 126），runsv 反复重启失败，表现为「重启 QtCar 卡住」。
- 修复 `patch_mount_bind()`：
  1. 挂载前按目标当前权限位 `chmod` 补丁文件（目标可执行时补丁文件也变为可执行，如 `755`）；
  2. bind 后再执行 `mount(NULL, target, NULL, MS_REMOUNT | MS_BIND | MS_NOSUID | MS_NODEV, NULL)` 清除 bind 继承的 `noexec`；
  3. remount 或回读校验失败时自动 `umount2(MNT_DETACH)` 回滚，不留半挂载状态。
- 实车确认：对已挂载的 `QtCar` 执行 `chmod 755` 后服务恢复运行；升级到 0.1.11 后从 App 重新挂载不再出现该问题。

### 0.1.10：界面字号加大到 1.40 倍
- `src/text.c` 的 `TEXT_UI_SCALE` 从 `1.25f` 调整为 `1.40f`，侧栏、标题、正文、按钮、SHA256 行与页脚文字统一再放大 12%。
- 首页每条补丁记录行高同步调整（普通 168px / 其它来源 196px），SHA256 两行、对比结果与来源行间距加大不重叠。

### 0.1.9：补丁文件 SHA256 与原厂对比标注
- 首页每个补丁文件新增两行 SHA-256 与一行对比结果：
  - `文件SHA256：...`（内置 C 实现 `src/sha256.c` 计算补丁文件自身 SHA-256）
  - `原厂SHA256：...`（固件 2026.2.11 原厂文件基准，见 `src/factory_hash.h`）
  - `对比结果：`绿色「与原厂一致」/ 橙色「已修改（SHA256 与原厂不同）」/ 灰色「未知（无原厂基准）」/ 红色「无法计算」
- 原厂基准获取方式：在车机私有挂载命名空间（`unshare -m`）里卸载 `/var/car-menu` 的 bind 覆盖后对底层原厂文件计算 SHA-256；固件升级或新增补丁文件时在 `src/factory_hash.h` 追加对应文件名与哈希即可。
- 目标查找候选目录新增 `/usr/lib`，因此 `libQtCore.so.4.8.7` 能正确匹配到 `/usr/lib/libQtCore.so.4.8.7`。
- 当前 2026.2.11 基准下：`QtCar`、`QtCarServer`、`libQtCarGUI.so.1.0.0`、`libQtCarVAPI.so.1.0.0` 为已修改；`libQtCarUIFramework.so.1.0.0`、`libQtCarUtils.so.1.0.0`、`libQtCore.so.4.8.7` 与原厂一致。

### 0.1.8：识别其它来源挂载（如 /var/car-menu）
- 首页挂载状态检测改为解析 `/proc/self/mountinfo`：取目标路径上 `mount id` 最大的最上层挂载，把源文件的 `root` 按同设备底层挂载点（如 `/var`）还原为真实路径。
  - 顶层来源就是本目录补丁文件 → 绿色「已挂载」，按钮为「卸载」；
  - 顶层来源是其它路径（如 `/var/car-menu/QtCar`、`/var/car-menu/libGUI.patch`）→ 蓝色「其它来源」徽章，行内显示「来源：/var/car-menu/...」，按钮为「覆盖挂载」（把本目录补丁叠到它上方）和「卸载」（移除当前最上层挂载）；
  - 目标没有 mountinfo 条目但 inode 与补丁一致时仍判为本目录已挂载（兼容硬链接测试 / 读不到 mountinfo 的降级）。
- 顶部统计改为「本目录生效 X/N · 其它来源 Y」；`tests/home_mount.sh` 新增伪造 mountinfo 验证其它来源状态，测试可用 `PATCHMANAGER_MOUNTINFO` 覆盖 mountinfo 路径。
- 说明：`/var/car-menu` 是车机原有的 bind 挂载层；从 App 点「覆盖挂载」会叠加在它之上，重启 QtCar 后生效。

### 0.1.7：新增「重启 QtCar」按钮
- 每个页面右上角「刷新状态」左侧新增「重启 QtCar」按钮（电源图标）：
  - 点击后 toast 提示「正在重启 QtCar，中控约 10 秒后恢复…」，后台异步执行 `/sbin/sv restart /service/qtcar`（`patchmanagerd` 本身继续运行，QtCar 重启后当前应用窗口会被关闭，从启动器重新打开即可）；
  - 挂载/卸载补丁、打开欢迎动画补丁后点它即可让新库生效。
- 测试/预览可用环境变量 `PATCHMANAGER_RESTART_CMD` 覆盖重启命令；`tests/smoke.sh` 用 `true` 验证点击与 toast。

### 0.1.6：文字放大 + 手动挂载/卸载
- 界面文字整体放大 25%（`src/text.c` 中 `TEXT_UI_SCALE 1.25f`，量测/绘制/段落排版统一缩放），侧栏加宽到 268px（大屏 296px）。
- 首页每个补丁文件行右侧新增按钮：
  - 未挂载且目标存在 → 蓝色「挂载」：直接 `mount --bind <补丁文件> <目标文件>` 并回读 inode 校验；
  - 已挂载 → 「卸载」：`umount2` 恢复原厂文件；
  - 目标不存在 → 只显示「目标不存在」，不提供按钮。
- 操作结果用 toast 提示（如「已挂载 · 重启 QtCar 后生效」「已卸载 · 重启 QtCar 后恢复原厂」或具体 errno 原因），随后自动重新扫描状态。
- 注意：挂载后仍需 `sv restart /service/qtcar` 才真正加载新库；车机重启后 bind 挂载会失效。

### 0.1.5：首页 · 补丁挂载状态
- 左侧新增首个选项卡「首页」（默认页），列出 `/var/wany/patchmanager/patch/` 里的每个补丁文件，并显示对应系统路径与挂载状态：
  - **已挂载**（绿色）：目标文件与补丁文件同 inode（即已 `mount --bind`），如 `/usr/tesla/UI/lib/libQtCarGUI.so.1.0.0`；
  - **未挂载**（黄色）：目标文件存在但仍是原厂文件；
  - **目标不存在**（红色）：对应系统路径下找不到同名文件。
- 顶部显示「已挂载 X / 共 N 个」，底部提示挂载生效需重启 QtCar、车机重启后需重新挂载；点「刷新状态」重新扫描。
- 目标路径推断：补丁文件名去掉 `.patch` 后缀，依次在 `/usr/tesla/UI/lib`、`/usr/tesla/UI/bin`、`/usr/tesla/UI/plugins`、`/usr/tesla/UI/audio`、`/usr/tesla/UI` 下查找。
- 测试/预览可用 `PATCHMANAGER_PATCH_DIR` 与 `PATCHMANAGER_TARGET_DIR` 覆盖目录。
- 页面索引：0 首页、1 欢迎动画、2 个性喇叭、3 行车播放、4 FSD控制权、5 OTA屏蔽与弹窗（`--page N`、键盘 ←/→ 同步）。

### 0.1.4：欢迎动画补丁开关
- 「欢迎动画」页控制面板加入一个开关（整行可点），状态通过读取补丁文件得到，等价于车机命令：
  `od -An -tx1 -j 59477280 -N 4 /var/wany/patchmanager/patch/libQtCarGUI.so.1.0.0.patch | tr -d ' \n'`
  - 返回 `41545553` → 开关关闭；返回 `b001c390` → 开关打开。
- 开关旁实时显示回读值：`[从文件中读取的机器码为XX]`；页内提示：
  `补丁地址：十进制59477280  十六进制0x38B8D20 原厂机器码为：41545553，补丁后机器码为b001c390`。
- 打开开关：把补丁后机器码 `b001c390`（字节 `b0 01 c3 90`）写到文件偏移 59477280；
  关闭开关：写回原厂机器码 `41545553`（字节 `41 54 55 53`）。写完自动回读并弹出 toast。
- 文件里是其它机器码或文件读取失败（未知状态）时：开关置灰禁用，行内状态标注「开关已禁用」，
  面板内给出黄色提示，点击行会弹 toast 提示但不写文件。
- 点「刷新状态」或切回「欢迎动画」页会重新读取机器码。
- **自定义**：补丁文件路径、偏移（唯一整数来源 `PERSONAL_PATCH_OFFSET`，十进制/十六进制提示文本运行时由它生成）、
  原厂/补丁后机器码全部集中在 `src/personal_patch.h` 的宏里，修改后重新 `make` 即可。

### 0.1.2 修复（0.1.1 后再次打开仍显示方块字）
- **根因**：每次关闭再打开应用，守护进程都会 `destroy_window()` + 重建 EGL 上下文，但字形图集纹理只在整个守护进程生命周期的
  第一次开窗时创建（`g_text_ready` 不重置、`text_init()` 见到 `s_face` 直接 return）。第二次起 `s_tex` 是旧上下文的失效 id，
  采样未绑定纹理得到 `alpha=1`，文字又变成实心方块——所以只有守护进程重启后的第一次打开正常。
- **修复**：`destroy_window()` 重置 `g_text_ready`；`text_init()` 每次都在当前 GL 上下文重新创建 RGBA 字形图集并清空字形缓存。
- `tests/smoke.sh` 新增「关闭后再打开」回归步骤（`10-reopen.png`）。

### 0.1.1 修复（2026.2.11 实车问题）
- **中文乱码/方块字**：真实 GLES2 窗口驱动下 `GL_ALPHA` 字形图集采样 `.a` 恒为 1（字形变实心方块），
  改为 `GL_RGBA` 图集（白色 + alpha=覆盖率）。离屏 pbuffer 预览无此问题，只有实车窗口才复现。
- **无法触摸**：车机 webapp 的触摸不走 X11 指针事件，而是由 `input-to-virtual` 生成窗口坐标系的虚拟设备
  `/dev/input/by-name/touch-WebApp.tesla.patchmanager`（ABS 0..1179 × 0..1039）。`patchmanagerd` 现在直接读该
  evdev 设备（MT 协议 B + BTN_TOUCH），转换成 `ui_pointer_down/move/up`。
- `webapp/tesla.patchmanager/config` 接管 `./run` 时改用 `sv restart chromium-input`（车机没有 `svctl_up`），
  保证一打开应用就创建虚拟触摸设备。

## 界面

- 左侧深色侧栏：品牌标 + `Patch管理器` + 版本号，收起按钮（状态写 `~/sidebar.collapsed`，重启后保持），
  十个选项卡：**首页 / 个性功能（含个性喇叭总开关）/ 行车播放 / 辅助驾驶 / FSD控制权 / 驾驶动态 / 红绿灯和停车标志 / OTA屏蔽与弹窗 / 系统功能 / 关于**；下方「其它服务重启」提供重启 QtCar-vehicle、QtCar-carserver、车鱼视听服务以及「进入维护模式」按钮。
- 主区：页标题 + 「刷新状态」按钮（带旋转动画与 toast）、导语、「控制面板」（个性功能页为 3 个原有补丁开关 + 个性喇叭总开关 + 机器码回读）；首页为「挂载状态」卡片、
  「补丁说明」卡片（补丁作用 / 关键函数 / 涉及文件 / 适用固件等），页脚「原生能力 · 固件 …」。
- 交互：鼠标/触摸点按切页、收起侧栏、刷新；滚轮与拖拽滚动；键盘 ←/→ 切页、↑/↓ 滚动。

![首页](preview/home.png)

![欢迎动画](preview/welcome.png)

![系统功能](preview/sys.png)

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
