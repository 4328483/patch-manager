# patch管理器 — 原生特斯拉 MCU（AMD）webapp（C + X11/EGL/GLES2/FreeType，无 Chromium/HTML）
VERSION   := 0.1.65
PKG       := patch-manager-$(VERSION)
CC        ?= gcc
OPT       ?= -O2 -g
CFLAGS    ?= $(OPT) -std=gnu11 -Wall -Wextra -Wno-unused-parameter
PKG_CFLAGS := $(shell pkg-config --cflags freetype2 x11 egl glesv2)
PKG_LIBS   := $(shell pkg-config --libs freetype2 x11 egl glesv2) -lm -lz

DAEMON_SRCS := src/common/patch_path.c src/common/patch_io.c src/gl2d.c src/text.c src/pngwrite.c src/sha256.c src/personal_patch.c src/ota_patch.c src/theater_patch.c src/ap_patch.c src/fsd_ctrl_patch.c src/drive_patch.c src/tls_patch.c src/sys_patch.c src/patch_mount.c src/ui.c src/main.c
SHELL_SRCS  := src/shell.c
HEADERS     := src/gl2d.h src/common/patch_path.h src/common/patch_io.h src/text.h src/pngwrite.h src/sha256.h src/factory_hash.h src/personal_patch.h src/ota_patch.h src/theater_patch.h src/ap_patch.h src/fsd_ctrl_patch.h src/drive_patch.h src/tls_patch.h src/sys_patch.h src/patch_mount.h src/app.h
DAEMON_OBJS := $(patsubst src/%.c,build/%.o,$(DAEMON_SRCS))
SHELL_OBJS  := $(patsubst src/%.c,build/%.o,$(SHELL_SRCS))

.PHONY: all icons preview smoke dist clean

all: bin/patchmanagerd bin/patchmanager-shell

build/%.o: src/%.c $(HEADERS) | build
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(PKG_CFLAGS) -c $< -o $@

build bin:
	mkdir -p $@

bin/patchmanagerd: $(DAEMON_OBJS) | bin
	$(CC) $(CFLAGS) $^ $(PKG_LIBS) -o $@

bin/patchmanager-shell: $(SHELL_OBJS) | bin
	$(CC) $(CFLAGS) $^ $(PKG_LIBS) -o $@

icons:
	python3 tools/gen_icons.py

# 离屏渲染四页预览图（Xvfb + pbuffer，不弹窗）
preview: all
	mkdir -p preview
	# 造新版 2026.26.300.12 稀疏样例补丁文件（写入原厂机器码），让预览显示真实读取状态
	mkdir -p /tmp/pm-preview-patch /tmp/pm-preview-target
	rm -f /tmp/pm-preview-patch/libQtCarGUI.so.1.0.0.patch
	truncate -s 90000000 /tmp/pm-preview-patch/libQtCarGUI.so.1.0.0.patch
	python3 -c 'p="/tmp/pm-preview-patch/libQtCarGUI.so.1.0.0.patch"; d={63931344:"e92ba860fe",63828496:"55534883",63836032:"41564155",66641608:"0f84a2010000",63835616:"55534883",63984896:"415741564155",47448929:"c5f857c06685c90f85b2010000c5fa114318",47448961:"c5f857c06685c90f8582010000c5fa11431c",47434161:"c5f157c94889dfc5f25a45184c89eec5fb11442428",47434213:"c5e957d24889dfc5ea5a451c4c89eec5fb11442428",37831460:"74a1",37831786:"7524",37835904:"746e",37910090:"0f85b0020000",37840039:"7737",63850464:"4883ec08",63850512:"55534883",63938864:"4883ec08e8",66724871:"0f85a3000000",66725080:"7579",48190834:"e8690956ff",48190971:"e8e00856ff",48190993:"e8ca0856ff",48191269:"e8b60756ff",48192264:"e8d30356ff",48192517:"e8d61456ff",48157650:"756c",48157664:"e8fb8a56ff",40050928:"41564155",40703063:"0f95c2",55241593:"400f9fc6",44666000:"41554154",63841888:"415653",47276720:"415455",53520176:"415653",53520304:"4156534883ec2864488b0425",53520944:"41545553",53520432:"41554154",47330135:"83e5fe",47306592:"4157",45906416:"0fb687de080000c3",63842880:"4156534883ec2864488b0425",53486321:"40887728",53487323:"440a70284521ee",63987968:"55534883ec28",63988320:"4883ec08",63957536:"4883ec08",63855664:"55534883ec28"}; f=open(p,"r+b"); [(f.seek(k), f.write(bytes.fromhex(v))) for k,v in d.items()]; f.close()'
	python3 -c 'p="/tmp/pm-preview-patch/libQtCarGUI.so.1.0.0.patch"; d={63903152:"55534883ec28",63858263:"7527",63903552:"415653",63903760:"55534883ec38",63858336:"55534883ec38",68471754:"7414",68472423:"7407",68474455:"7407"}; f=open(p,"r+b"); [(f.seek(k), f.write(bytes.fromhex(v))) for k,v in d.items()]; f.close()'
	# FSD控制权：GUI 12 处原厂机器码
	python3 -c 'p="/tmp/pm-preview-patch/libQtCarGUI.so.1.0.0.patch"; d={63984896:"4157415641",63970928:"4155415455",63847264:"4154555348",63994528:"4883ec08e8",63850112:"4154555348",63993424:"4154555348",63993856:"4154555348",63993696:"4156534883",63994016:"4155415455",47030848:"4155415455",47029488:"55534883ec",47029616:"55534883ec"}; f=open(p,"r+b"); [(f.seek(k), f.write(bytes.fromhex(v))) for k,v in d.items()]; f.close()'
	rm -f /tmp/pm-preview-patch/ChromiumWebAppAdapter
	truncate -s 10000000 /tmp/pm-preview-patch/ChromiumWebAppAdapter
	python3 -c 'p="/tmp/pm-preview-patch/ChromiumWebAppAdapter"; f=open(p,"r+b"); f.seek(4843117); f.write(bytes.fromhex("400f94c6")); f.close()'
	# 目标目录里放一个独立文件（不同 inode），首页预览显示「未挂载」
	printf 'system lib placeholder\n' > /tmp/pm-preview-target/libQtCarGUI.so.1.0.0
	rm -f /tmp/pm-preview-patch/libQtCarVAPI.so.1.0.0.patch
	truncate -s 9000000 /tmp/pm-preview-patch/libQtCarVAPI.so.1.0.0.patch
	python3 -c 'p="/tmp/pm-preview-patch/libQtCarVAPI.so.1.0.0.patch"; d={7560416:"4883ec08",7560464:"55534883",7897235:"83e07f",7901953:"83e001",7565216:"415455534883ec20",7697920:"55534883ec28",7565616:"55534883ec28",7667488:"4883ec08",7698272:"4883ec08"}; f=open(p,"r+b"); [(f.seek(k), f.write(bytes.fromhex(v))) for k,v in d.items()]; f.close()'
	python3 -c 'p="/tmp/pm-preview-patch/libQtCarVAPI.so.1.0.0.patch"; d={7613104:"55534883ec28",7568215:"7527",7613504:"415653",7613712:"55534883ec38",7568288:"55534883ec38"}; f=open(p,"r+b"); [(f.seek(k), f.write(bytes.fromhex(v))) for k,v in d.items()]; f.close()'
	# FSD控制权：VAPI 12 处原厂机器码
	python3 -c 'p="/tmp/pm-preview-patch/libQtCarVAPI.so.1.0.0.patch"; d={7694848:"4157415641",7680880:"4155415455",7557216:"4154555348",7704480:"4883ec08e8",7560064:"4154555348",7703376:"4154555348",7703808:"4154555348",7703648:"4156534883",7703968:"4155415455",7970432:"4155415455",7969072:"55534883ec",7969200:"55534883ec"}; f=open(p,"r+b"); [(f.seek(k), f.write(bytes.fromhex(v))) for k,v in d.items()]; f.close()'
	# 系统功能：libQtCarUtils 原厂机器码
	rm -f /tmp/pm-preview-patch/libQtCarUtils.so.1.0.0.patch
	truncate -s 6000000 /tmp/pm-preview-patch/libQtCarUtils.so.1.0.0.patch
	python3 -c 'p="/tmp/pm-preview-patch/libQtCarUtils.so.1.0.0.patch"; f=open(p,"r+b"); f.seek(4704979); f.write(bytes.fromhex("0f84b7040000")); f.close()'
	# 系统功能：QtCarServer 原厂机器码
	rm -f /tmp/pm-preview-patch/QtCarServer.patch
	truncate -s 22433000 /tmp/pm-preview-patch/QtCarServer.patch
	python3 -c 'p="/tmp/pm-preview-patch/QtCarServer.patch"; d={12733312:"55534883ec28",12733840:"415455534883",12734096:"5553488d3507",12682871:"7527",12683120:"5553488d35e7"}; f=open(p,"r+b"); [(f.seek(k), f.write(bytes.fromhex(v))) for k,v in d.items()]; f.close()'
	# 目标目录里放一个独立文件（不同 inode），首页预览显示「未挂载」
	printf 'system lib placeholder\n' > /tmp/pm-preview-target/libQtCarGUI.so.1.0.0
	for spec in "0 home" "1 personal" "2 theater" "3 fsd" "4 fsdctrl" "5 drive" "6 tls" "7 ota" "8 sys" "9 about"; do \
		set -- $$spec; \
		PATCHMANAGER_PATCH_FILE=/tmp/pm-preview-patch/libQtCarGUI.so.1.0.0.patch \
		PATCHMANAGER_VAPI_PATCH_FILE=/tmp/pm-preview-patch/libQtCarVAPI.so.1.0.0.patch \
		PATCHMANAGER_UTILS_PATCH_FILE=/tmp/pm-preview-patch/libQtCarUtils.so.1.0.0.patch \
		PATCHMANAGER_SERVER_PATCH_FILE=/tmp/pm-preview-patch/QtCarServer.patch \
		PATCHMANAGER_PATCH_DIR=/tmp/pm-preview-patch PATCHMANAGER_TARGET_DIR=/tmp/pm-preview-target \
		xvfb-run -a -s "-screen 0 1600x1200x24" ./bin/patchmanagerd --shot preview/$$2.png --page $$1 --width 1180 --height 1040 --home /tmp/pm-preview-home || exit 1; \
	done

# 窗口级冒烟测试：Xvfb + 真实窗口 + xdotool 点击 + 重连，截图写到 preview/smoke
smoke: all
	sh tests/smoke.sh preview/smoke

# 打包：dist/patch-manager-$(VERSION).tar.gz，标准发布包结构
dist: all icons
	mkdir -p dist
	rm -rf dist/$(PKG)
	mkdir -p dist/$(PKG)/bin dist/$(PKG)/scripts dist/$(PKG)/webapp/tesla.patchmanager
	cp bin/patchmanagerd bin/patchmanager-shell dist/$(PKG)/bin/
	cp scripts/start.sh scripts/stop.sh scripts/registerIcon.sh scripts/status.sh scripts/update.sh scripts/uninstall.sh dist/$(PKG)/scripts/
	cp webapp/tesla.patchmanager/* dist/$(PKG)/webapp/tesla.patchmanager/
	cp install.sh README.md CHANGELOG.md dist/$(PKG)/
	cd dist/$(PKG) && find bin scripts webapp -type f | sort | xargs sha256sum > SHA256SUMS && sha256sum -c SHA256SUMS >/dev/null
	tar czf dist/$(PKG).tar.gz -C dist $(PKG)
	rm -rf dist/$(PKG)
	@echo "dist/patch-manager-$(VERSION).tar.gz built"

clean:
	rm -rf build bin/patchmanagerd bin/patchmanager-shell
