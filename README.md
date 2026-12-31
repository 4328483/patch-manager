# Patch管理器

**特斯拉 MCU（AMD）车机上的原生补丁管理工具**：不用电脑、不用敲命令，直接在车机屏幕上完成补丁写入、挂载、状态回读和恢复。

当前版本：**0.1.64** · 适用固件：**2026.26.300.12** · 平台：**Tesla MCU（AMD）**

[下载最新版](https://github.com/4328483/patch-manager/releases/latest) · [更新日志](CHANGELOG.md) · [源码仓库](https://github.com/4328483/patch-manager)

---

## 它能做什么？

- **一键开关补丁**：个性功能、行车播放、辅助驾驶、FSD 控制权、驾驶动态、红绿灯和停车标志、OTA 屏蔽、系统功能，共 10 个页面、40+ 个独立开关；
- **一键挂载 / 卸载**：首页集中查看补丁文件状态，支持挂载全部、卸载全部、删除挂载文件、复制缺失文件路径；
- **写入前安全校验**：每次写入前核对原厂机器码，遇到未知或不一致的机器码自动禁用开关，避免误改；
- **随时恢复原厂**：关闭开关会写回原厂机器码；补丁以挂载方式生效，不覆盖原厂系统文件，重启即可还原；
- **在线更新**：关于页可直接检查 GitHub 新版本、下载校验并自动安装，更新失败自动回滚；
- **原生车机界面**：使用 X11 + EGL + OpenGL ES 2.0 + FreeType 直接绘制，不依赖 HTML / Chromium，启动快、占用低；
- **服务管理**：侧栏提供重启 QtCar、qtcar-vehicle、qtcar-carserver、车鱼视听服务和进入维护模式的快捷按钮。

## 功能一览

| 页面 | 可以做什么 |
|---|---|
| **首页** | 查看所有补丁文件的挂载状态与原厂哈希对比；挂载全部 / 卸载全部；复制缺失文件路径；删除挂载文件（先取消挂载并恢复原厂）；重启 QtCar、qtcar-vehicle、qtcar-carserver、车鱼视听服务；进入维护模式 |
| **个性功能** | `01 副驾驶出风口关闭`、`02 车辆欢迎动画`、`03 前雾灯开关许可`、`04 前雾灯按钮显示`、`05 前雾灯车型检测`、`06 个性喇叭`，6 个开关彼此独立 |
| **行车播放** | `01 剧场/视频/游戏 放行许可`、`02 车鱼视听放行`、`03 行驶中允许游戏`，分别控制剧场/视频、车鱼视听和行驶中游戏的限制 |
| **辅助驾驶** | `01 智能召唤距离 1000m`、`02 解除界面限制（AP 仍需真实系带）`、`03 自动换挡`、`04 AP 速度限制` |
| **FSD 控制权** | 12 个独立开关：FSD 控制开关、批准区域、应用可用、允许控制、允许自动启用、驻车启动、FSD 面板启动、驻车启动偏好、目的地行为、DAS 驻车启动、DAS 全自动驾驶、DAS 全自动驾驶启用 |
| **驾驶动态** | `01 牵引力控制滑块`、`02 加速模式显示三档`（含性能档） |
| **红绿灯和停车标志** | 9 个独立开关（GUI 5 处 + VAPI 4 处）：开放 FSD 停控能力、允许自动停控、停止点位视为已批准、开放停车点地图数据、放行国家/地区码白名单等 |
| **OTA 屏蔽与弹窗** | `01 关闭 OTA 更新检查`、`02 屏蔽状态栏更新项图标`、`03 屏蔽更新弹窗图标`、`04 屏蔽软件更新管理` |
| **系统功能** | `01 配置变化后不自动重启`、`02 远程摄像头访问`、`03 喷漆车间自定义车膜` |
| **关于** | 查看版本、适用固件、补丁目录、日志路径与功能概览；**检查更新 / 立即更新** |

## 界面预览

| 首页 · 挂载状态与快捷服务 | 个性功能 · 6 个独立开关 |
|:---:|:---:|
| ![首页](docs/screenshots/home.png) | ![个性功能](docs/screenshots/personal.png) |

| 行车播放 · 3 个放行开关 | 辅助驾驶 · 4 个开关 |
|:---:|:---:|
| ![行车播放](docs/screenshots/theater.png) | ![辅助驾驶](docs/screenshots/autopilot.png) |

| FSD 控制权 · 12 个独立开关 | 系统功能 · 3 个开关 |
|:---:|:---:|
| ![FSD控制权](docs/screenshots/fsd-control.png) | ![系统功能](docs/screenshots/system.png) |

| 关于 · GitHub 在线更新 |
|:---:|
| ![关于](docs/screenshots/about.png) |

## 安全与兼容性

- 适用固件：**2026.26.300.12**，平台：**MCU（AMD）**；HW4 车型请自行测试；
- 所有开关写入前都会检查原厂机器码，**遇到未知机器码自动禁用**，不会盲写；
- 修改补丁后需要重启 QtCar 生效；涉及 VAPI 的补丁还要同时重启 `qtcar-vehicle`；远程摄像头访问还需重启 `QtCarServer`（`qtcar-carserver`）；
- 程序不修改原厂系统文件，补丁以 `/var/wany/patchmanager/patch/` 下的补丁文件挂载生效，关闭开关或卸载挂载即可恢复原厂；
- 首页删除挂载文件前会先取消挂载并恢复原厂文件，取消失败则中止删除。

## 下载与安装

### 1. 下载安装包

前往 [Releases](https://github.com/4328483/patch-manager/releases/latest) 下载 `patch-manager-0.1.64.tar.gz`，上传到车机任意目录。

### 2. 安装到车机

在车机上以 root 执行：

```sh
tar xzf patch-manager-0.1.64.tar.gz
sh patch-manager-0.1.64/install.sh
```

安装脚本会自动完成：

1. 校验安装包与 `SHA256SUMS`；
2. 安装到 `/var/wany/patchmanager`，保留已有配置与补丁文件；
3. 启动守护进程 `patchmanagerd`；
4. 注册启动器图标「Patch管理器」（首次或车机重启后需要重新注册，P 挡下屏幕会黑约 10 秒）。

仅安装、不自动启动和注册图标：

```sh
sh patch-manager-0.1.64/install.sh --no-start
```

手动启动与注册：

```sh
sh /var/wany/patchmanager/scripts/start.sh
sh /var/wany/patchmanager/scripts/registerIcon.sh
```

之后在车机启动器点击「Patch管理器」图标即可。`scripts/stop.sh` 结束程序，`scripts/status.sh` 查看运行状态。

## 在线更新

- 入口：**关于** 页 → **在线更新** 卡片 → **检查更新** / **立即更新**；
- 更新清单：<https://raw.githubusercontent.com/4328483/patch-manager/main/latest.json>
- 更新包：GitHub Release 资产 `patch-manager-<版本>.tar.gz`；
- 更新流程：比较版本 → 下载安装包 → 校验大小、SHA256 与包内 `SHA256SUMS` → 备份旧版本 → 安装 → 同步启动器图标 → 重启 Patch管理器；
- 安装或重启失败会自动恢复旧版本，已有配置与补丁文件保持不变；
- 更新脚本：`scripts/update.sh`，也可手动执行 `sh scripts/update.sh check` 检查更新。

## 从源码构建

依赖：`gcc make pkg-config libfreetype-dev libx11-dev libegl1-mesa-dev libgles2-mesa-dev zlib1g-dev python3-pil`，预览另需 `xvfb-run`。

```sh
make            # 生成 bin/patchmanagerd 与 bin/patchmanager-shell
make icons      # 重新生成 webapp 图标
make preview    # 离屏渲染十个页面到 preview/
make smoke      # Xvfb 真实窗口冒烟测试
make dist       # 生成 dist/patch-manager-<版本>.tar.gz
```

常用回归测试：

```sh
sh tests/personal_toggle.sh    # 个性功能 6 个开关
sh tests/theater_toggle.sh     # 行车播放 3 个开关
sh tests/ap_toggle.sh          # 辅助驾驶 4 个开关
sh tests/fsd_ctrl_toggle.sh    # FSD 控制权 12 个开关
sh tests/ota_toggle.sh         # OTA 屏蔽与弹窗 4 个开关
sh tests/sys_toggle.sh         # 系统功能 3 个开关
sh tests/update_check_test.sh  # 在线更新清单校验
```

## 项目结构

```text
src/                 守护进程与薄壳源码（C11）
  gl2d.[ch]          EGL/X11 + GLES2 2D 渲染（圆角矩形/圆环/线条/纹理）
  text.[ch]          FreeType 字形图集、UTF-8、中英混排自动换行
  ui.c               主题配色、侧栏/主区/卡片/toast、页面绘制与交互
  personal_patch.c   个性功能（6 个开关）
  theater_patch.c    行车播放（3 个开关）
  ap_patch.c         辅助驾驶（4 个开关）
  fsd_ctrl_patch.c   FSD 控制权（12 个开关）
  drive_patch.c      驾驶动态（2 个开关）
  tls_patch.c        红绿灯和停车标志（9 个开关）
  ota_patch.c        OTA 屏蔽与弹窗（4 个开关）
  sys_patch.c        系统功能（3 个开关）
  patch_mount.c      补丁文件扫描与挂载状态识别
  main.c             patchmanagerd 主程序与 unix socket 协议
  shell.c            patchmanager-shell 薄壳
webapp/tesla.patchmanager/   特斯拉 webapp 启动器包
scripts/              车机端 start/stop/registerIcon/status/update 脚本
tests/                Xvfb 界面与补丁读写回归测试
tools/gen_icons.py    生成启动器图标
install.sh            车机端安装/升级脚本
```

## 更新日志

完整版本记录见 [CHANGELOG.md](CHANGELOG.md)。

- **0.1.64**：关于页新增 GitHub 在线更新，支持检查更新、下载校验、自动安装与失败回滚；
- **0.1.63**：行车播放新增「行驶中允许游戏」，个性功能前雾灯拆分为 3 个独立开关；
- **0.1.62**：首页挂载状态新增「删除挂载文件」按钮；
- **0.1.61**：侧栏新增「进入维护模式」，安装脚本默认自动启动并注册图标。

---

作者：**悦哥** · 适用固件：**2026.26.300.12** · 平台：**Tesla MCU（AMD）**
