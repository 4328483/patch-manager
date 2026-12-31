/* shell.c — patchmanager-shell：特斯拉 webapp 的“原生页面”外壳
 *
 * config 脚本把 Chromium 的 ./run 换成这个程序。它自己不画界面：
 *   1. 连上 patchmanagerd 的 unix socket，发送 OPEN <窗口名> <宽> <高> <pid>，由守护进程建窗并绘制；
 *   2. 收到 WAKE / PAUSE 通知（--notify）时转发给守护进程；
 *   3. 守护进程不在时退回本地 X11 占位窗口，并持续尝试重连。
 *
 * 与车机原生 webapp shell 协议保持一致（OPEN / WAKE / PAUSE / CLOSE）。
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define SHELL_VERSION "0.1.35"
#define DEFAULT_SOCKET "/run/wany/patchmanager/shell.sock"

static volatile sig_atomic_t g_stop = 0;
static int g_sigpipe[2] = { -1, -1 };

static void on_signal(int sig)
{
    (void)sig;
    g_stop = 1;
    if (g_sigpipe[1] >= 0) {
        char c = 'x';
        ssize_t r = write(g_sigpipe[1], &c, 1);
        (void)r;
    }
}

static void msleep(int ms)
{
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static int connect_daemon(const char *sock_path)
{
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return -1;
    struct sockaddr_un sa;
    memset(&sa, 0, sizeof sa);
    sa.sun_family = AF_UNIX;
    snprintf(sa.sun_path, sizeof sa.sun_path, "%.*s", (int)sizeof sa.sun_path - 1, sock_path);
    if (connect(fd, (struct sockaddr *)&sa, sizeof sa) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static int send_line(int fd, const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0) return -1;
    if (n > (int)sizeof buf - 1) n = (int)sizeof buf - 1;
    ssize_t w = write(fd, buf, (size_t)n);
    return w == n ? 0 : -1;
}

/* 读取一行（行尾 \n）；返回：>0 行长度，0 对端关闭，-1 超时/错误 */
static int read_line(int fd, char *out, int cap, int timeout_ms)
{
    int len = 0;
    for (;;) {
        struct pollfd pfd;
        pfd.fd = fd;
        pfd.events = POLLIN;
        int r = poll(&pfd, 1, timeout_ms);
        if (r <= 0) {
            if (r < 0 && errno == EINTR && g_stop) return 0;
            return -1;
        }
        char c;
        ssize_t n = read(fd, &c, 1);
        if (n <= 0) return 0;
        if (c == '\n') { out[len] = 0; return len > 0 ? len : 1; }
        if (len < cap - 1) out[len++] = c;
    }
}

/* ---------------------------------------------------------------- 占位窗口 */

typedef struct {
    Display *dpy;
    Window win;
    int w, h, px, py;
} Placeholder;

static int placeholder_open(Placeholder *ph, const char *name, int w, int h, int px, int py)
{
    memset(ph, 0, sizeof *ph);
    ph->dpy = XOpenDisplay(NULL);
    if (!ph->dpy) return -1;
    int scr = DefaultScreen(ph->dpy);
    Window root = RootWindow(ph->dpy, scr);
    XSetWindowAttributes swa;
    memset(&swa, 0, sizeof swa);
    swa.background_pixel = BlackPixel(ph->dpy, scr);
    swa.border_pixel = 0;
    swa.event_mask = ExposureMask | StructureNotifyMask;
    ph->win = XCreateWindow(ph->dpy, root, px, py, (unsigned)w, (unsigned)h, 0,
                            CopyFromParent, InputOutput, CopyFromParent,
                            CWBackPixel | CWBorderPixel | CWEventMask, &swa);
    if (!ph->win) { XCloseDisplay(ph->dpy); ph->dpy = NULL; return -1; }
    XStoreName(ph->dpy, ph->win, name);
    Atom net_wm_name = XInternAtom(ph->dpy, "_NET_WM_NAME", False);
    Atom utf8 = XInternAtom(ph->dpy, "UTF8_STRING", False);
    XChangeProperty(ph->dpy, ph->win, net_wm_name, utf8, 8, PropModeReplace,
                    (const unsigned char *)name, (int)strlen(name));
    Atom pid_atom = XInternAtom(ph->dpy, "_NET_WM_PID", False);
    unsigned long pid = (unsigned long)getpid();
    XChangeProperty(ph->dpy, ph->win, pid_atom, XA_CARDINAL, 32, PropModeReplace,
                    (const unsigned char *)&pid, 1);
    XClassHint ch;
    ch.res_name = (char *)"chromium-browser";
    ch.res_class = (char *)"Chromium-browser";
    XSetClassHint(ph->dpy, ph->win, &ch);
    XMapWindow(ph->dpy, ph->win);
    XFlush(ph->dpy);
    ph->w = w; ph->h = h; ph->px = px; ph->py = py;
    return 0;
}

static void placeholder_close(Placeholder *ph)
{
    if (ph->dpy) {
        if (ph->win) XDestroyWindow(ph->dpy, ph->win);
        XCloseDisplay(ph->dpy);
    }
    memset(ph, 0, sizeof *ph);
}

static void placeholder_wait(Placeholder *ph, int ms)
{
    if (!ph->dpy) { msleep(ms); return; }
    struct pollfd fds[2];
    int n = 0;
    fds[n].fd = ConnectionNumber(ph->dpy); fds[n].events = POLLIN; n++;
    if (g_sigpipe[0] >= 0) { fds[n].fd = g_sigpipe[0]; fds[n].events = POLLIN; n++; }
    int r = poll(fds, (nfds_t)n, ms);
    if (r > 0 && (fds[0].revents & POLLIN)) {
        XEvent ev;
        while (XPending(ph->dpy) > 0) {
            XNextEvent(ph->dpy, &ev);
            if (ev.type == Expose) XClearWindow(ph->dpy, ph->win);
        }
    }
    if (g_sigpipe[0] >= 0 && r > 0) {
        char tmp[64];
        while (read(g_sigpipe[0], tmp, sizeof tmp) > 0) {}
    }
}

/* ---------------------------------------------------------------- 通知模式 */

static int notify_mode(const char *sock_path, const char *what)
{
    const char *cmd = NULL;
    if (strcmp(what, "wake") == 0) cmd = "WAKE\n";
    else if (strcmp(what, "pause") == 0) cmd = "PAUSE\n";
    else { fprintf(stderr, "patchmanager-shell: --notify expects wake|pause\n"); return 2; }
    int fd = connect_daemon(sock_path);
    if (fd < 0) return 0; /* 守护进程不在时通知直接忽略 */
    ssize_t w = write(fd, cmd, strlen(cmd));
    if (w > 0) {
        char resp[64];
        read_line(fd, resp, sizeof resp, 300);
    }
    close(fd);
    return 0;
}

/* ---------------------------------------------------------------- 主循环 */

int main(int argc, char **argv)
{
    const char *name = "WebApp.tesla.patchmanager";
    int width = 1180, height = 1040, pos_x = 0, pos_y = 0;
    int standalone = 0;
    const char *notify = NULL;
    char sock_path[512] = "";

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--name") && i + 1 < argc) name = argv[++i];
        else if (!strcmp(argv[i], "--width") && i + 1 < argc) width = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--height") && i + 1 < argc) height = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--pos-x") && i + 1 < argc) pos_x = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--pos-y") && i + 1 < argc) pos_y = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--socket") && i + 1 < argc) snprintf(sock_path, sizeof sock_path, "%s", argv[++i]);
        else if (!strcmp(argv[i], "--standalone")) standalone = 1;
        else if (!strcmp(argv[i], "--notify") && i + 1 < argc) notify = argv[++i];
        else if (!strcmp(argv[i], "--version")) { printf("patchmanager-shell %s\n", SHELL_VERSION); return 0; }
        else if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            printf("usage: %s [--name TITLE] [--width W] [--height H] [--pos-x X] [--pos-y Y]\n"
                   "          [--socket PATH] [--standalone] [--notify wake|pause]\n", argv[0]);
            return 0;
        }
        else { fprintf(stderr, "patchmanager-shell: unknown option %s\n", argv[i]); return 2; }
    }
    if (!sock_path[0]) {
        const char *env = getenv("PATCHMANAGER_SOCKET");
        snprintf(sock_path, sizeof sock_path, "%s", (env && *env) ? env : DEFAULT_SOCKET);
    }
    if (notify) return notify_mode(sock_path, notify);

    if (pipe(g_sigpipe) != 0) { g_sigpipe[0] = g_sigpipe[1] = -1; }
    else {
        fcntl(g_sigpipe[0], F_SETFL, O_NONBLOCK);
        fcntl(g_sigpipe[1], F_SETFL, O_NONBLOCK);
    }
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);

    Placeholder ph;
    memset(&ph, 0, sizeof ph);
    int placeholder_up = 0;
    int warned_no_sock = 0;

    while (!g_stop) {
        int fd = connect_daemon(sock_path);
        if (fd < 0) {
            if (!warned_no_sock) {
                fprintf(stderr, "patchmanager-shell: patchmanagerd socket unavailable (%s), falling back to local X11 placeholder\n", sock_path);
                warned_no_sock = 1;
            }
            if (standalone || !placeholder_up) {
                if (!placeholder_up && standalone) {
                    if (placeholder_open(&ph, name, width, height, pos_x, pos_y) == 0) {
                        placeholder_up = 1;
                        fprintf(stderr, "patchmanager-shell: fallback X11 mapped '%s' (%dx%d+%d+%d, win=0x%lx, pid=%lu)\n",
                                name, width, height, pos_x, pos_y, (unsigned long)ph.win, (unsigned long)getpid());
                    } else {
                        fprintf(stderr, "patchmanager-shell: XOpenDisplay failed (DISPLAY=%s)\n",
                                getenv("DISPLAY") ? getenv("DISPLAY") : "(unset)");
                    }
                }
            }
            /* 等待一段时间后重试；期间响应信号与占位窗口事件 */
            for (int waited = 0; waited < 800 && !g_stop; waited += 50) placeholder_wait(&ph, 50);
            continue;
        }
        if (placeholder_up) { placeholder_close(&ph); placeholder_up = 0; }

        if (send_line(fd, "OPEN %s %d %d %lu\n", name, width, height, (unsigned long)getpid()) != 0) {
            close(fd);
            msleep(200);
            continue;
        }
        char resp[128];
        int r = read_line(fd, resp, sizeof resp, 1500);
        if (r > 0 && strncmp(resp, "OK", 2) == 0) {
            fprintf(stderr, "patchmanager-shell: delegated '%s' (%dx%d, pid=%lu) to patchmanagerd\n",
                    name, width, height, (unsigned long)getpid());
            warned_no_sock = 0;
        } else {
            fprintf(stderr, "patchmanager-shell: patchmanagerd refused OPEN (%s)\n", r > 0 ? resp : "no reply");
            close(fd);
            msleep(500);
            continue;
        }

        /* 已委托：等待断开或退出信号 */
        int disconnected = 0;
        while (!g_stop && !disconnected) {
            struct pollfd fds[2];
            int n = 0;
            fds[n].fd = fd; fds[n].events = POLLIN; n++;
            if (g_sigpipe[0] >= 0) { fds[n].fd = g_sigpipe[0]; fds[n].events = POLLIN; n++; }
            int pr = poll(fds, (nfds_t)n, 1000);
            if (pr < 0) {
                if (errno == EINTR) continue;
                break;
            }
            if (pr == 0) continue;
            if (g_sigpipe[0] >= 0 && (fds[1].revents & POLLIN)) {
                char tmp[64];
                while (read(g_sigpipe[0], tmp, sizeof tmp) > 0) {}
            }
            if (fds[0].revents & (POLLIN | POLLHUP | POLLERR)) {
                char line[256];
                int lr = read_line(fd, line, sizeof line, 50);
                if (lr == 0) { disconnected = 1; break; }
                if (lr > 0) {
                    if (!strcmp(line, "CLOSE") || !strcmp(line, "BYE")) { g_stop = 1; break; }
                }
            }
        }
        close(fd);
        if (!g_stop && disconnected) {
            fprintf(stderr, "patchmanager-shell: patchmanagerd disconnected; waiting for reconnect/SIGTERM\n");
            for (int waited = 0; waited < 500 && !g_stop; waited += 50) {
                if (g_sigpipe[0] >= 0) {
                    struct pollfd pfd;
                    pfd.fd = g_sigpipe[0]; pfd.events = POLLIN;
                    if (poll(&pfd, 1, 50) > 0) { char tmp[64]; while (read(g_sigpipe[0], tmp, sizeof tmp) > 0) {} }
                } else msleep(50);
            }
        }
    }

    if (placeholder_up) placeholder_close(&ph);
    return 0;
}