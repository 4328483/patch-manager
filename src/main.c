/* main.c — patchmanagerd：常驻守护进程
 *
 * 负责：
 *   1. 监听 unix socket（默认 <run-dir>/shell.sock），接收 patchmanager-shell 的 OPEN / WAKE / PAUSE
 *   2. 在 DISPLAY 上创建 X11 窗口（名字即 QtCar 寻找的 WebApp.tesla.patchmanager），并用 EGL/GLES2 自绘界面
 *   3. 接收 X11 鼠标/触摸事件、滚轮，驱动界面交互
 *   4. --shot 离屏渲染一帧 PNG（开发期用来检查界面）
 */
#define _GNU_SOURCE
#include "app.h"
#include "gl2d.h"
#include "text.h"
#include "pngwrite.h"

#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
#include <linux/input.h>

#define MAX_CLIENTS 4
#define MAX_WIN_W 4096
#define MAX_WIN_H 4096

static Display *g_dpy = NULL;
static Window   g_win = 0;
static int      g_have_win = 0;
static int      g_egl_ready = 0;
static int      g_text_ready = 0;
static char     g_font[512] = "";
static int      g_listen_fd = -1;
static char     g_sock_path[600] = "";
static int      g_clients[MAX_CLIENTS];
static int      g_win_owner = -1; /* 发送 OPEN 的外壳连接，只有它断开才销毁窗口 */
static char     g_cbuf[MAX_CLIENTS][1024];
static int      g_clen[MAX_CLIENTS];
static volatile sig_atomic_t g_stop = 0;
static App      g_app;

/* ------------------------------------------------------------------ 触摸（虚拟 uinput 设备）
 *
 * 这台车机（2026.26.300.12 / INFOZ）的 webapp 触摸不走 X11 指针事件：QtCar 通过 input-to-virtual
 * 把物理触摸转发成一个名为 "touch-<窗口名>" 的虚拟输入设备（窗口坐标），Chromium 自己读它。
 * 原生窗口没有人替我们合成鼠标事件，所以由守护进程直接读取该 evdev 设备。
 */
static int  g_touch_fd = -1;
static char g_touch_locked[256] = "";   /* --touch-dev 指定的固定路径（测试用） */
static char g_win_name[128] = "WebApp.tesla.patchmanager";
static double g_touch_next_scan = 0.0;
static int g_touch_minx = 0, g_touch_maxx = 1179, g_touch_miny = 0, g_touch_maxy = 1039;
static int g_touch_x = 0, g_touch_y = 0;
static int g_touch_down = 0;        /* 已向界面发出按下 */
static int g_touch_mt_down = 0, g_touch_btn_down = 0;

static double now_sec(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static void on_signal(int sig)
{
    (void)sig;
    g_stop = 1;
}

/* ------------------------------------------------------------------ 触摸设备 */

static int g_touch_sent_x = 0, g_touch_sent_y = 0;

static void touch_reset_state(void)
{
    g_touch_down = 0; g_touch_mt_down = 0; g_touch_btn_down = 0;
}

static void touch_close(void)
{
    if (g_touch_fd >= 0) {
        if (g_touch_down && g_have_win && !g_app.paused)
            ui_pointer_up(&g_app, (float)g_touch_sent_x, (float)g_touch_sent_y);
        close(g_touch_fd);
        g_touch_fd = -1;
        fprintf(stderr, "patchmanagerd: touch device closed\n");
    }
    touch_reset_state();
}

static int touch_map(int raw, int lo, int hi, int size)
{
    int span = hi - lo + 1;
    if (size <= 0) size = 1;
    if (span <= 0) span = size;
    int v = (int)((long long)(raw - lo) * size / span);
    if (v < 0) v = 0;
    if (v >= size) v = size - 1;
    return v;
}

static void touch_dispatch_sync(void)
{
    int w = g_app.w > 0 ? g_app.w : 1180;
    int h = g_app.h > 0 ? g_app.h : 1040;
    int x = touch_map(g_touch_x, g_touch_minx, g_touch_maxx, w);
    int y = touch_map(g_touch_y, g_touch_miny, g_touch_maxy, h);
    int want = (g_touch_btn_down || g_touch_mt_down) != 0;
    if (!g_have_win || g_app.paused) { g_touch_down = 0; return; }
    if (want && !g_touch_down) {
        g_touch_down = 1;
        g_touch_sent_x = x; g_touch_sent_y = y;
        ui_pointer_down(&g_app, (float)x, (float)y);
    } else if (want && g_touch_down) {
        if (x != g_touch_sent_x || y != g_touch_sent_y) {
            g_touch_sent_x = x; g_touch_sent_y = y;
            ui_pointer_move(&g_app, (float)x, (float)y);
        }
    } else if (!want && g_touch_down) {
        g_touch_down = 0;
        ui_pointer_up(&g_app, (float)g_touch_sent_x, (float)g_touch_sent_y);
    }
}

static void touch_read_events(void)
{
    if (g_touch_fd < 0) return;
    struct input_event evs[32];
    for (;;) {
        ssize_t r = read(g_touch_fd, evs, sizeof evs);
        if (r > 0) {
            int n = (int)(r / (ssize_t)sizeof(struct input_event));
            for (int i = 0; i < n; i++) {
                struct input_event *e = &evs[i];
                if (e->type == EV_ABS) {
                    switch (e->code) {
                    case ABS_X: case ABS_MT_POSITION_X: g_touch_x = e->value; break;
                    case ABS_Y: case ABS_MT_POSITION_Y: g_touch_y = e->value; break;
                    case ABS_MT_TRACKING_ID: g_touch_mt_down = (e->value >= 0); break;
                    default: break;
                    }
                } else if (e->type == EV_KEY && e->code == BTN_TOUCH) {
                    g_touch_btn_down = (e->value != 0);
                } else if (e->type == EV_SYN && e->code == SYN_REPORT) {
                    touch_dispatch_sync();
                }
            }
            continue;
        }
        if (r == 0) return;
        if (errno == EINTR) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK) return;
        fprintf(stderr, "patchmanagerd: touch device lost (%s)\n", strerror(errno));
        touch_close();
        g_touch_next_scan = now_sec() + 0.5;
        return;
    }
}

/* 打开触摸设备：优先 --touch-dev，其次 /dev/input/by-name/touch-<窗口名>，再按名字扫 event 节点 */
static int touch_try_open(void)
{
    char want[160], path[320];
    int fd = -1;
    if (g_touch_locked[0]) {
        fd = open(g_touch_locked, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) return -1;
        path[0] = 0;
        snprintf(path, sizeof path, "%s", g_touch_locked);
        goto config;
    }
    snprintf(want, sizeof want, "touch-%s", g_win_name);
    snprintf(path, sizeof path, "/dev/input/by-name/%s", want);
    fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd >= 0) {
        char nm[128] = "";
        if (ioctl(fd, EVIOCGNAME(sizeof nm - 1), nm) < 0 || strcmp(nm, want) != 0) { close(fd); fd = -1; }
        else goto config;
    }
    for (int i = 0; i < 32; i++) {
        snprintf(path, sizeof path, "/dev/input/event%d", i);
        fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        char nm[128] = "";
        if (ioctl(fd, EVIOCGNAME(sizeof nm - 1), nm) == 0 && strcmp(nm, want) == 0) goto config;
        close(fd);
        fd = -1;
    }
    return -1;

config:;
    struct input_absinfo ax, ay;
    memset(&ax, 0, sizeof ax); memset(&ay, 0, sizeof ay);
    int okx = (ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &ax) == 0 && ax.maximum > ax.minimum);
    if (!okx) okx = (ioctl(fd, EVIOCGABS(ABS_X), &ax) == 0 && ax.maximum > ax.minimum);
    int oky = (ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &ay) == 0 && ay.maximum > ay.minimum);
    if (!oky) oky = (ioctl(fd, EVIOCGABS(ABS_Y), &ay) == 0 && ay.maximum > ay.minimum);
    if (okx) { g_touch_minx = ax.minimum; g_touch_maxx = ax.maximum; }
    if (oky) { g_touch_miny = ay.minimum; g_touch_maxy = ay.maximum; }
    g_touch_x = g_touch_minx; g_touch_y = g_touch_miny;
    touch_reset_state();
    fprintf(stderr, "patchmanagerd: touch device %s opened (x %d..%d, y %d..%d)\n",
            path, g_touch_minx, g_touch_maxx, g_touch_miny, g_touch_maxy);
    return fd;
}

static void touch_poll_tick(double now)
{
    if (g_touch_fd >= 0) return;
    if (now < g_touch_next_scan) return;
    int fd = touch_try_open();
    if (fd >= 0) g_touch_fd = fd;
    else g_touch_next_scan = now + 0.5;
}

/* ------------------------------------------------------------------ 窗口 */

static void destroy_window(void)
{
    if (g_egl_ready) { g2_shutdown(); g_egl_ready = 0; }
    if (g_win && g_dpy) {
        XDestroyWindow(g_dpy, g_win);
        XFlush(g_dpy);
    }
    g_win = 0;
    g_have_win = 0;
    g_app.paused = 1;
    /* GL 上下文随窗口销毁，字形图集纹理（s_tex）也随之失效；
     * 下次开窗必须重建纹理并重传字形，否则采样到未绑定纹理（alpha=1）会再次显示成实心方块。 */
    g_text_ready = 0;
    touch_reset_state();
    fprintf(stderr, "patchmanagerd: window destroyed\n");
}

static int create_window(const char *name, int w, int h)
{
    if (!g_dpy) {
        fprintf(stderr, "patchmanagerd: no X display\n");
        return -1;
    }
    if (w < 320) w = 320;
    if (h < 240) h = 240;
    if (w > MAX_WIN_W) w = MAX_WIN_W;
    if (h > MAX_WIN_H) h = MAX_WIN_H;

    int scr = DefaultScreen(g_dpy);
    Window root = RootWindow(g_dpy, scr);
    Visual *vis = DefaultVisual(g_dpy, scr);
    int depth = DefaultDepth(g_dpy, scr);
    Colormap cmap = XCreateColormap(g_dpy, root, vis, AllocNone);

    XSetWindowAttributes swa;
    memset(&swa, 0, sizeof swa);
    swa.background_pixel = 0x191A1C;
    swa.border_pixel = 0;
    swa.colormap = cmap;
    swa.event_mask = ExposureMask | StructureNotifyMask | ButtonPressMask |
                     ButtonReleaseMask | PointerMotionMask | KeyPressMask;

    Window win = XCreateWindow(g_dpy, root, 0, 0, (unsigned)w, (unsigned)h, 0, depth,
                               InputOutput, vis,
                               CWBackPixel | CWBorderPixel | CWColormap | CWEventMask, &swa);
    if (!win) {
        fprintf(stderr, "patchmanagerd: XCreateWindow failed\n");
        XFreeColormap(g_dpy, cmap);
        return -1;
    }
    XStoreName(g_dpy, win, name);
    Atom net_wm_name = XInternAtom(g_dpy, "_NET_WM_NAME", False);
    Atom utf8 = XInternAtom(g_dpy, "UTF8_STRING", False);
    XChangeProperty(g_dpy, win, net_wm_name, utf8, 8, PropModeReplace,
                    (const unsigned char *)name, (int)strlen(name));
    Atom pid_atom = XInternAtom(g_dpy, "_NET_WM_PID", False);
    unsigned long pid = (unsigned long)getpid();
    XChangeProperty(g_dpy, win, pid_atom, XA_CARDINAL, 32, PropModeReplace,
                    (const unsigned char *)&pid, 1);
    /* 与原生 webapp 的占位窗口保持相同的 WM_CLASS，便于 QtCar 识别 */
    XClassHint ch;
    ch.res_name = (char *)"chromium-browser";
    ch.res_class = (char *)"Chromium-browser";
    XSetClassHint(g_dpy, win, &ch);
    XSizeHints *sh = XAllocSizeHints();
    if (sh) {
        sh->flags = PSize | PMinSize;
        sh->width = w; sh->height = h;
        sh->min_width = 320; sh->min_height = 240;
        XSetWMNormalHints(g_dpy, win, sh);
        XFree(sh);
    }
    XMapRaised(g_dpy, win);
    XFlush(g_dpy);
    g_win = win;
    g_have_win = 1;
    fprintf(stderr, "patchmanagerd: window '%s' mapped (%dx%d, win=0x%lx)\n", name, w, h, (unsigned long)win);
    return 0;
}

static int ensure_window(const char *name, int w, int h)
{
    if (!name || !*name) name = "WebApp.tesla.patchmanager";
    if (g_have_win && g_app.w == w && g_app.h == h) {
        XMapRaised(g_dpy, g_win);
        XFlush(g_dpy);
        g_app.paused = 0;
        g_app.dirty = 1;
        return 0;
    }
    if (g_have_win) destroy_window();
    if (create_window(name, w, h)) return -1;
    if (!g_egl_ready) {
        if (g2_init_window(g_dpy, g_win, w, h)) {
            fprintf(stderr, "patchmanagerd: EGL init failed\n");
            XDestroyWindow(g_dpy, g_win);
            g_win = 0; g_have_win = 0; g_app.paused = 1;
            return -1;
        }
        g_egl_ready = 1;
    }
    if (!g_text_ready) {
        g_text_ready = 1;
        text_init(g_font[0] ? g_font : NULL);
    }
    g_app.w = w;
    g_app.h = h;
    g_app.scroll = 0;
    g_app.max_scroll = 0;
    g_app.paused = 0;
    g_app.dirty = 1;
    return 0;
}

/* ------------------------------------------------------------------ X11 事件 */

static void drain_x_events(void)
{
    XEvent ev;
    while (g_dpy && XPending(g_dpy) > 0) {
        XNextEvent(g_dpy, &ev);
        switch (ev.type) {
        case Expose:
            g_app.dirty = 1;
            break;
        case ConfigureNotify:
            if (g_have_win && ev.xconfigure.window == g_win) {
                int nw = ev.xconfigure.width, nh = ev.xconfigure.height;
                if (nw >= 320 && nh >= 240 && (nw != g_app.w || nh != g_app.h)) {
                    g_app.w = nw;
                    g_app.h = nh;
                    g_app.dirty = 1;
                }
            }
            break;
        case ButtonPress:
            if (ev.xbutton.button == Button1) {
                ui_pointer_down(&g_app, (float)ev.xbutton.x, (float)ev.xbutton.y);
            } else if (ev.xbutton.button == Button4) {
                ui_scroll(&g_app, -90.0f);
            } else if (ev.xbutton.button == Button5) {
                ui_scroll(&g_app, 90.0f);
            }
            break;
        case ButtonRelease:
            if (ev.xbutton.button == Button1)
                ui_pointer_up(&g_app, (float)ev.xbutton.x, (float)ev.xbutton.y);
            break;
        case MotionNotify:
            ui_pointer_move(&g_app, (float)ev.xmotion.x, (float)ev.xmotion.y);
            break;
        case KeyPress: {
            KeySym ks = XLookupKeysym(&ev.xkey, 0);
            if (ks == XK_Left || ks == XK_Right) {
                int p = g_app.page + (ks == XK_Right ? 1 : -1);
                if (p < 0) p = PM_PAGE_COUNT - 1;
                if (p >= PM_PAGE_COUNT) p = 0;
                g_app.page = p;
                g_app.scroll = 0;
                g_app.dirty = 1;
            } else if (ks == XK_Up) ui_scroll(&g_app, -90.0f);
            else if (ks == XK_Down) ui_scroll(&g_app, 90.0f);
            break;
        }
        default:
            break;
        }
    }
}

/* ------------------------------------------------------------------ unix socket 服务 */

static void client_reply(int idx, const char *msg)
{
    if (g_clients[idx] >= 0) {
        ssize_t r = write(g_clients[idx], msg, strlen(msg));
        (void)r;
    }
}

static void client_close(int idx)
{
    if (g_clients[idx] >= 0) {
        close(g_clients[idx]);
        g_clients[idx] = -1;
        fprintf(stderr, "patchmanagerd: shell disconnected\n");
        if (idx == g_win_owner) {
            g_win_owner = -1;
            if (g_have_win) destroy_window();
        }
    }
    g_clen[idx] = 0;
}

static void handle_line(int idx, char *line)
{
    /* 去掉行尾空白 */
    size_t n = strlen(line);
    while (n > 0 && (line[n - 1] == '\r' || line[n - 1] == '\n' || line[n - 1] == ' ')) line[--n] = 0;
    if (!n) return;
    if (strncmp(line, "OPEN ", 5) == 0) {
        char name[128] = "WebApp.tesla.patchmanager";
        int w = 1180, h = 1040;
        unsigned long pid = 0;
        int got = sscanf(line + 5, "%127s %d %d %lu", name, &w, &h, &pid);
        if (got < 3) { client_reply(idx, "ERR bad OPEN\n"); return; }
        if (!g_touch_locked[0] && strcmp(name, g_win_name) != 0) {
            if (g_touch_fd >= 0) touch_close();  /* 换窗口名后重新找对应的 touch-<name> 设备 */
            snprintf(g_win_name, sizeof g_win_name, "%s", name);
            g_touch_next_scan = 0.0;
        }
        fprintf(stderr, "patchmanagerd: OPEN name=%s %dx%d pid=%lu\n", name, w, h, pid);
        if (ensure_window(name, w, h) == 0) { g_win_owner = idx; client_reply(idx, "OK\n"); }
        else client_reply(idx, "ERR window\n");
    } else if (strcmp(line, "WAKE") == 0) {
        g_app.paused = 0;
        if (g_have_win) { XMapRaised(g_dpy, g_win); XFlush(g_dpy); }
        g_app.dirty = 1;
        client_reply(idx, "OK\n");
    } else if (strcmp(line, "PAUSE") == 0) {
        g_app.paused = 1;
        touch_reset_state();
        client_reply(idx, "OK\n");
    } else if (strcmp(line, "CLOSE") == 0) {
        client_reply(idx, "BYE\n");
        client_close(idx);
    } else if (strcmp(line, "PING") == 0) {
        client_reply(idx, "PONG\n");
    } else {
        client_reply(idx, "ERR unknown\n");
    }
}

static void client_read(int idx)
{
    char tmp[512];
    ssize_t r = read(g_clients[idx], tmp, sizeof tmp);
    if (r <= 0) {
        if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return;
        client_close(idx);
        return;
    }
    int n = (int)r;
    if (g_clen[idx] + n >= (int)sizeof(g_cbuf[idx])) { g_clen[idx] = 0; client_reply(idx, "ERR line too long\n"); return; }
    memcpy(g_cbuf[idx] + g_clen[idx], tmp, (size_t)n);
    g_clen[idx] += n;
    g_cbuf[idx][g_clen[idx]] = 0;
    char *start = g_cbuf[idx];
    char *nl;
    while ((nl = strchr(start, '\n')) != NULL) {
        *nl = 0;
        char line[1024];
        snprintf(line, sizeof line, "%s", start);
        /* 剩余部分前移 */
        int rest = g_clen[idx] - (int)(nl + 1 - g_cbuf[idx]);
        char tail[1024];
        if (rest > 0) memcpy(tail, nl + 1, (size_t)rest);
        g_clen[idx] = rest;
        if (rest > 0) memcpy(g_cbuf[idx], tail, (size_t)rest);
        g_cbuf[idx][g_clen[idx]] = 0;
        start = g_cbuf[idx];
        int before = g_clients[idx];
        handle_line(idx, line);
        if (g_clients[idx] != before) return; /* 被 CLOSE 关闭 */
    }
}

static void accept_clients(void)
{
    for (;;) {
        int fd = accept4(g_listen_fd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
        if (fd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            break;
        }
        int slot = -1;
        for (int i = 0; i < MAX_CLIENTS; i++) if (g_clients[i] < 0) { slot = i; break; }
        if (slot < 0) {
            const char *busy = "ERR busy\n";
            ssize_t w = write(fd, busy, strlen(busy));
            (void)w;
            close(fd);
            continue;
        }
        g_clients[slot] = fd;
        g_clen[slot] = 0;
        fprintf(stderr, "patchmanagerd: shell connected\n");
    }
}

static int mkdir_p(const char *path)
{
    char tmp[600];
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    return mkdir(tmp, 0755);
}

static int setup_socket(const char *path)
{
    char dir[600];
    snprintf(dir, sizeof dir, "%s", path);
    char *slash = strrchr(dir, '/');
    if (slash) { *slash = 0; mkdir_p(dir); }
    unlink(path);
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) { perror("patchmanagerd: socket"); return -1; }
    struct sockaddr_un sa;
    memset(&sa, 0, sizeof sa);
    sa.sun_family = AF_UNIX;
    snprintf(sa.sun_path, sizeof sa.sun_path, "%.*s", (int)sizeof sa.sun_path - 1, path);
    if (bind(fd, (struct sockaddr *)&sa, sizeof sa) < 0) {
        fprintf(stderr, "patchmanagerd: bind %s failed: %s\n", path, strerror(errno));
        close(fd);
        return -1;
    }
    chmod(path, 0666);
    if (listen(fd, 8) < 0) {
        fprintf(stderr, "patchmanagerd: listen failed: %s\n", strerror(errno));
        close(fd);
        return -1;
    }
    return fd;
}

/* ------------------------------------------------------------------ 离屏截图 */

static int run_shot(const char *out, int page, int w, int h, const char *home, const char *firmware)
{
    if (w < 200) w = 1180;
    if (h < 200) h = 1040;
    g_dpy = XOpenDisplay(NULL); /* xvfb-run 等提供 DISPLAY；失败也可尝试 EGL 默认显示 */
    if (g2_init_pbuffer(w, h)) {
        fprintf(stderr, "patchmanagerd: EGL pbuffer init failed\n");
        return 1;
    }
    text_init(g_font[0] ? g_font : NULL);
    app_init(&g_app, home, firmware);
    app_load_prefs(&g_app);
    g_app.collapsed = 0;
    g_app.w = w;
    g_app.h = h;
    g_app.page = (page < 0 || page >= PM_PAGE_COUNT) ? 0 : page;
    g_app.now = 0;
    g_app.paused = 0;
    g_app.dirty = 0;
    ui_draw(&g_app);

    unsigned char *buf = (unsigned char *)malloc((size_t)w * h * 4);
    unsigned char *flip = (unsigned char *)malloc((size_t)w * h * 4);
    if (!buf || !flip) return 1;
    g2_read_pixels(buf);
    for (int y = 0; y < h; y++)
        memcpy(flip + (size_t)y * w * 4, buf + (size_t)(h - 1 - y) * w * 4, (size_t)w * 4);
    int rc = png_write_rgba(out, flip, w, h);
    free(buf); free(flip);
    g2_shutdown();
    if (g_dpy) XCloseDisplay(g_dpy);
    fprintf(stderr, "patchmanagerd: shot %s (%dx%d, page %d) %s\n", out, w, h, g_app.page, rc == 0 ? "ok" : "failed");
    return rc == 0 ? 0 : 1;
}

/* ------------------------------------------------------------------ main */

static void usage(const char *prog)
{
    printf("patchmanagerd " PM_VERSION "\n"
           "usage: %s [--home DIR] [--run-dir DIR] [--socket PATH] [--font PATH] [--firmware STR]\n"
           "          [--touch-dev PATH] [--shot FILE [--page N] [--width W] [--height H]]\n", prog);
}

int main(int argc, char **argv)
{
    char home[512] = "/var/wany/patchmanager";
    char run_dir[512] = "/run/wany/patchmanager";
    char sock_arg[600] = "";
    char shot[600] = "";
    char firmware[64] = PM_FIRMWARE_DEFAULT;
    int shot_page = 0, shot_w = 1180, shot_h = 1040;

    static const struct { const char *name; int has_arg; } opts[] = {
        { "--home", 1 }, { "--run-dir", 1 }, { "--socket", 1 }, { "--font", 1 }, { "--firmware", 1 },
        { "--touch-dev", 1 }, { "--shot", 1 }, { "--page", 1 }, { "--width", 1 }, { "--height", 1 },
        { "--help", 0 }, { "--version", 0 }, { NULL, 0 }
    };
    for (int i = 1; i < argc; i++) {
        int matched = 0;
        for (int k = 0; opts[k].name; k++) {
            if (strcmp(argv[i], opts[k].name) != 0) continue;
            matched = 1;
            if (!opts[k].has_arg) {
                if (!strcmp(argv[i], "--version")) { printf("patchmanagerd %s\n", PM_VERSION); return 0; }
                usage(argv[0]);
                return 0;
            }
            if (i + 1 >= argc) { fprintf(stderr, "patchmanagerd: %s needs a value\n", argv[i]); return 2; }
            const char *val = argv[++i];
            if (!strcmp(opts[k].name, "--home")) snprintf(home, sizeof home, "%s", val);
            else if (!strcmp(opts[k].name, "--run-dir")) snprintf(run_dir, sizeof run_dir, "%s", val);
            else if (!strcmp(opts[k].name, "--socket")) snprintf(sock_arg, sizeof sock_arg, "%s", val);
            else if (!strcmp(opts[k].name, "--font")) snprintf(g_font, sizeof g_font, "%s", val);
            else if (!strcmp(opts[k].name, "--firmware")) snprintf(firmware, sizeof firmware, "%s", val);
            else if (!strcmp(opts[k].name, "--touch-dev")) snprintf(g_touch_locked, sizeof g_touch_locked, "%s", val);
            else if (!strcmp(opts[k].name, "--shot")) snprintf(shot, sizeof shot, "%s", val);
            else if (!strcmp(opts[k].name, "--page")) shot_page = atoi(val);
            else if (!strcmp(opts[k].name, "--width")) shot_w = atoi(val);
            else if (!strcmp(opts[k].name, "--height")) shot_h = atoi(val);
            break;
        }
        if (!matched) { fprintf(stderr, "patchmanagerd: unknown option %s\n", argv[i]); return 2; }
    }

    if (shot[0]) return run_shot(shot, shot_page, shot_w, shot_h, home, firmware);

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);

    for (int i = 0; i < MAX_CLIENTS; i++) g_clients[i] = -1;
    app_init(&g_app, home, firmware);
    app_load_prefs(&g_app);
    g_app.paused = 1;

    g_dpy = XOpenDisplay(NULL);
    if (!g_dpy) {
        fprintf(stderr, "patchmanagerd: cannot open X display (DISPLAY=%s)\n",
                getenv("DISPLAY") ? getenv("DISPLAY") : "(unset)");
        return 1;
    }
    XSetErrorHandler(NULL);

    if (sock_arg[0]) snprintf(g_sock_path, sizeof g_sock_path, "%s", sock_arg);
    else snprintf(g_sock_path, sizeof g_sock_path, "%s/shell.sock", run_dir);
    g_listen_fd = setup_socket(g_sock_path);
    if (g_listen_fd < 0) return 1;
    fprintf(stderr, "patchmanagerd %s ready: display=%s socket=%s home=%s\n",
            PM_VERSION, DisplayString(g_dpy), g_sock_path, home);

    g_app.now = now_sec();
    while (!g_stop) {
        /* Xlib 一次 read 可能把多条事件读进用户态缓冲，fd 不再可读；先清空缓冲里已到的事件 */
        if (XPending(g_dpy) > 0) drain_x_events();
        struct pollfd fds[4 + MAX_CLIENTS];
        int map[4 + MAX_CLIENTS];
        int n = 0;
        fds[n].fd = ConnectionNumber(g_dpy); fds[n].events = POLLIN; map[n] = -1; n++;
        fds[n].fd = g_listen_fd; fds[n].events = POLLIN; map[n] = -2; n++;
        if (g_touch_fd >= 0) { fds[n].fd = g_touch_fd; fds[n].events = POLLIN; map[n] = -3; n++; }
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (g_clients[i] >= 0) {
                fds[n].fd = g_clients[i]; fds[n].events = POLLIN; map[n] = i; n++;
            }
        }
        g_app.now = now_sec();
        touch_poll_tick(g_app.now);
        int timeout = 500;
        double nt = ui_next_timer(&g_app);
        if (nt >= 0.0) {
            int ms = (int)(nt * 1000.0) + 1;
            if (ms < 4) ms = 4;
            if (ms < timeout) timeout = ms;
        }
        if (ui_animating(&g_app)) timeout = 16;

        int r = poll(fds, (nfds_t)n, timeout);
        g_app.now = now_sec();
        if (r > 0) {
            for (int k = 0; k < n; k++) {
                if (!(fds[k].revents & (POLLIN | POLLHUP | POLLERR))) continue;
                if (map[k] == -1) drain_x_events();
                else if (map[k] == -2) accept_clients();
                else if (map[k] == -3) touch_read_events();
                else if (g_clients[map[k]] >= 0) client_read(map[k]);
            }
        } else if (r < 0 && errno != EINTR) {
            break;
        }
        if (XPending(g_dpy) > 0) drain_x_events();
        g_app.now = now_sec();
        ui_tick(&g_app);
        if (g_app.dirty && g_have_win && g_egl_ready && !g_app.paused) {
            g_app.dirty = 0;
            ui_draw(&g_app);
            XFlush(g_dpy); /* 把软件 GL 的 PutImage 立即推给 X 服务器，避免画面滞后一帧 */
        }
    }

    if (g_have_win) destroy_window();
    touch_close();
    if (g_listen_fd >= 0) { close(g_listen_fd); unlink(g_sock_path); }
    text_shutdown();
    if (g_dpy) XCloseDisplay(g_dpy);
    fprintf(stderr, "patchmanagerd: stopped\n");
    return 0;
}