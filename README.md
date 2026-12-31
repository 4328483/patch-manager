# patch-manager 在线更新仓库

Patch管理器（Tesla MCU AMD 2026.26.300.12）GitHub 在线更新文件仓库。

## 车机更新地址

- 更新清单：`https://raw.githubusercontent.com/4328483/patch-manager/main/latest.json`
- 0.1.63 安装包：`https://github.com/4328483/patch-manager/releases/download/v0.1.63/patch-manager-0.1.63.tar.gz`

## 发布新版本

1. 在 GitHub Releases 新建 tag（例如 `v0.1.64`）并上传 `patch-manager-0.1.64.tar.gz`；
2. 更新根目录 `latest.json` 的 `version`、`url`、`sha256`、`size`、`notes`；
3. 车机端读取 `latest.json` 并校验 SHA256 后安装。
