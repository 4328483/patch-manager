/* patch_mount.c — 扫描 patch 目录，解析 mountinfo 判断本目录/其它来源挂载状态 */
#define _GNU_SOURCE
#include "patch_mount.h"
#include "sha256.h"
#include "factory_hash.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/mount.h>
#include <unistd.h>

/* 各功能页会读写的系统挂载文件：首页缺哪个就允许一键从系统目录复制到 patch 目录 */
static const char *const REQUIRED_FILES[] = {
    "libQtCarGUI.so.1.0.0",
    "libQtCarVAPI.so.1.0.0",
    "libQtCarUtils.so.1.0.0",
    "ChromiumWebAppAdapter",
    "QtCarServer",
};

const char *patch_mount_dir(void)
{
    const char *env = getenv("PATCHMANAGER_PATCH_DIR");
    return (env && *env) ? env : PATCH_DIR_DEFAULT;
}

/* 去掉 .patch 后缀得到目标文件名（如 libQtCarGUI.so.1.0.0） */
static void strip_patch_suffix(const char *file, char *out, size_t cap)
{
    size_t n = strlen(file);
    const char *suf = ".patch";
    size_t m = strlen(suf);
    if (n > m && strcmp(file + n - m, suf) == 0) n -= m;
    if (n >= cap) n = cap - 1;
    memcpy(out, file, n);
    out[n] = 0;
}

static int file_exists(const char *path, struct stat *st)
{
    return stat(path, st) == 0;
}

/* 按候选目录列表找目标文件；env PATCHMANAGER_TARGET_DIR 存在时只查它 */
static void resolve_target(const char *base, char *out, size_t cap, int *target_ok)
{
    static const char *dirs[] = {
        PATCH_TARGET_DIR_DEFAULT,
        "/usr/tesla/UI/bin",
        "/usr/tesla/UI/plugins",
        "/usr/tesla/UI/audio",
        "/usr/tesla/UI",
        "/usr/lib"
    };
    const char *env = getenv("PATCHMANAGER_TARGET_DIR");
    struct stat st;
    *target_ok = 0;
    if (env && *env) {
        snprintf(out, cap, "%s/%s", env, base);
        if (file_exists(out, &st) && S_ISREG(st.st_mode)) *target_ok = 1;
        return;
    }
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
        char p[512];
        snprintf(p, sizeof p, "%s/%s", dirs[i], base);
        if (file_exists(p, &st) && S_ISREG(st.st_mode)) {
            snprintf(out, cap, "%s", p);
            *target_ok = 1;
            return;
        }
    }
    /* 没找到也给出默认推断路径，便于界面显示 */
    snprintf(out, cap, "%s/%s", PATCH_TARGET_DIR_DEFAULT, base);
}

/* ------------------------------------------------------------------ mountinfo 解析 */

typedef struct MountRec {
    int  id;
    char dev[32];          /* major:minor */
    char root[512];        /* 文件系统内根路径（已解码 \040 等） */
    char point[512];       /* 挂载点（已解码） */
    char fstype[64];
    char source[512];      /* 设备/来源字段（已解码） */
} MountRec;

static void decode_mount_field(const char *in, char *out, size_t cap)
{
    size_t o = 0;
    for (size_t i = 0; in[i] && o + 1 < cap; i++) {
        if (in[i] == '\\' && in[i + 1] >= '0' && in[i + 1] <= '7' &&
            in[i + 2] >= '0' && in[i + 2] <= '7' && in[i + 3] >= '0' && in[i + 3] <= '7') {
            int v = (in[i + 1] - '0') * 64 + (in[i + 2] - '0') * 8 + (in[i + 3] - '0');
            out[o++] = (char)v;
            i += 3;
        } else {
            out[o++] = in[i];
        }
    }
    out[o] = 0;
}

static void strip_trailing_slash(char *s)
{
    size_t n = strlen(s);
    while (n > 1 && s[n - 1] == '/') s[--n] = 0;
}

static int parse_mountinfo(const char *path, MountRec **out, int *out_n)
{
    FILE *f = fopen(path, "r");
    *out = NULL;
    *out_n = 0;
    if (!f) return -1;
    MountRec *arr = NULL;
    int n = 0, cap = 0;
    char *line = NULL;
    size_t linecap = 0;
    ssize_t len;
    while ((len = getline(&line, &linecap, f)) > 0) {
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = 0;
        MountRec r;
        memset(&r, 0, sizeof r);
        r.id = -1;
        int field = 0;
        int got_fs = 0;
        char *save = NULL;
        for (char *tok = strtok_r(line, " ", &save); tok; tok = strtok_r(NULL, " ", &save)) {
            if (field == 0) r.id = atoi(tok);
            else if (field == 2) snprintf(r.dev, sizeof r.dev, "%s", tok);
            else if (field == 3) decode_mount_field(tok, r.root, sizeof r.root);
            else if (field == 4) decode_mount_field(tok, r.point, sizeof r.point);
            if (got_fs == 1) {
                decode_mount_field(tok, r.fstype, sizeof r.fstype);
                got_fs = 2;
            } else if (got_fs == 2) {
                decode_mount_field(tok, r.source, sizeof r.source);
                got_fs = 3;
            } else if (strcmp(tok, "-") == 0) {
                got_fs = 1;
            }
            field++;
        }
        if (r.id < 0 || r.point[0] != '/' || r.dev[0] == 0) continue;
        strip_trailing_slash(r.point);
        strip_trailing_slash(r.root);
        if (n == cap) {
            int ncap = cap ? cap * 2 : 64;
            MountRec *na = realloc(arr, (size_t)ncap * sizeof *na);
            if (!na) break;
            arr = na;
            cap = ncap;
        }
        arr[n++] = r;
    }
    free(line);
    fclose(f);
    *out = arr;
    *out_n = n;
    return 0;
}

static const char *mountinfo_path(void)
{
    const char *env = getenv("PATCHMANAGER_MOUNTINFO");
    return (env && *env) ? env : PATCH_MOUNTINFO_DEFAULT;
}

/* 把挂载条目的 root（文件系统内路径）还原为可见文件路径：
 * 找同 dev 且 root="/" 的底层挂载点（如 /var），拼成 /var + /car-menu/QtCar。
 * 找不到底层挂载时直接用 root（便于测试用绝对路径模拟）。 */
static void resolve_source_path(const MountRec *recs, int n, const MountRec *m,
                                char *out, size_t cap)
{
    const MountRec *base = NULL;
    for (int i = 0; i < n; i++) {
        if (strcmp(recs[i].dev, m->dev) != 0) continue;
        if (strcmp(recs[i].root, "/") != 0) continue;
        if (recs[i].point[0] != '/') continue;
        if (!base || strlen(recs[i].point) > strlen(base->point)) base = &recs[i];
    }
    if (base) {
        if (strcmp(m->root, "/") == 0) {
            snprintf(out, cap, "%.*s", (int)cap - 1, base->point);
        } else {
            const char *p = strcmp(base->point, "/") == 0 ? "" : base->point;
            size_t plen = strlen(p), rlen = strlen(m->root);
            if (plen > cap - 1) plen = cap - 1;
            if (rlen > cap - 1 - plen) rlen = cap - 1 - plen;
            memcpy(out, p, plen);
            memcpy(out + plen, m->root, rlen);
            out[plen + rlen] = 0;
        }
    } else {
        if (m->root[0] == '/')
            snprintf(out, cap, "%s", m->root);
        else if (m->source[0] == '/')
            snprintf(out, cap, "%s", m->source);
        else
            snprintf(out, cap, "%s", m->root[0] ? m->root : m->source);
    }
    strip_trailing_slash(out);
}

/* 取目标路径上最上层挂载条目：mountinfo 同 mount_point 的后出现者叠在上面。
 * 注意不能按 mount id 取最大：实测车机上覆盖挂载的 id 可能比下层 /var/car-menu 挂载更小
 * （例如 563 叠在 601 之上），按 id 会错误选中下层，界面一直显示「其它来源」。 */
static const MountRec *top_mount_for(const MountRec *recs, int n, const char *target)
{
    const MountRec *best = NULL;
    for (int i = 0; i < n; i++) {
        if (strcmp(recs[i].point, target) == 0) best = &recs[i];
    }
    return best;
}

static int same_file_or_path(const char *a, const char *b)
{
    struct stat sa, sb;
    if (stat(a, &sa) == 0 && stat(b, &sb) == 0 &&
        sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino) return 1;
    char ra[PATH_MAX], rb[PATH_MAX];
    if (realpath(a, ra) && realpath(b, rb) && strcmp(ra, rb) == 0) return 1;
    if (strcmp(a, b) == 0) return 1;
    return 0;
}

static int cmp_entry(const void *a, const void *b)
{
    const PatchEntry *ea = (const PatchEntry *)a;
    const PatchEntry *eb = (const PatchEntry *)b;
    return strcmp(ea->file, eb->file);
}

/* 检查单个补丁文件是否存在、是否已经通过 bind 挂载生效（不做 SHA-256，供功能页状态标记用） */
int patch_file_mount_status(const char *patch_path)
{
    if (!patch_path || !*patch_path) return PATCH_FILE_MISSING;
    struct stat pst;
    if (!file_exists(patch_path, &pst) || !S_ISREG(pst.st_mode)) return PATCH_FILE_MISSING;

    const char *base = strrchr(patch_path, '/');
    base = base ? base + 1 : patch_path;
    char stripped[256];
    strip_patch_suffix(base, stripped, sizeof stripped);
    char target[512];
    int target_ok = 0;
    resolve_target(stripped, target, sizeof target, &target_ok);
    if (!target_ok) return PATCH_FILE_UNMOUNTED;

    struct stat tst;
    if (file_exists(target, &tst) && tst.st_dev == pst.st_dev && tst.st_ino == pst.st_ino)
        return PATCH_FILE_MOUNTED;

    MountRec *recs = NULL;
    int rec_n = 0;
    if (parse_mountinfo(mountinfo_path(), &recs, &rec_n) == 0) {
        char real_target[PATH_MAX];
        const char *match_target = target;
        if (realpath(target, real_target)) match_target = real_target;
        const MountRec *top = top_mount_for(recs, rec_n, match_target);
        if (top) {
            char src[512];
            resolve_source_path(recs, rec_n, top, src, sizeof src);
            int ok = same_file_or_path(src, patch_path);
            free(recs);
            return ok ? PATCH_FILE_MOUNTED : PATCH_FILE_UNMOUNTED;
        }
        free(recs);
    }
    return PATCH_FILE_UNMOUNTED;
}

void patch_mounts_scan(PatchMounts *pm)
{
    memset(pm, 0, sizeof *pm);
    snprintf(pm->dir, sizeof pm->dir, "%s", patch_mount_dir());
    DIR *d = opendir(pm->dir);
    if (!d) {
        pm->dir_ok = 0;
        snprintf(pm->err, sizeof pm->err, "无法打开补丁目录（%s）", strerror(errno));
    } else {
        pm->dir_ok = 1;

        MountRec *recs = NULL;
        int rec_n = 0;
        /* mountinfo 读不到不致命：退回 stat inode 判断 */
        (void)parse_mountinfo(mountinfo_path(), &recs, &rec_n);

        struct dirent *de;
        while ((de = readdir(d)) != NULL && pm->n < PATCH_MOUNT_MAX) {
            if (de->d_name[0] == '.') continue;
            char ppath[768];
            snprintf(ppath, sizeof ppath, "%s/%s", pm->dir, de->d_name);
            struct stat pst;
            if (!file_exists(ppath, &pst) || !S_ISREG(pst.st_mode)) continue;

            PatchEntry *e = &pm->items[pm->n];
            snprintf(e->file, sizeof e->file, "%s", de->d_name);
            char base[240];
            strip_patch_suffix(e->file, base, sizeof base);
            resolve_target(base, e->target, sizeof e->target, &e->target_ok);

            e->mounted = 0;
            e->mount_state = PATCH_MOUNT_NONE;
            e->mount_source[0] = 0;
            if (e->target_ok) {
                struct stat tst;
                /* 先按内容身份判断：目标文件 inode 与补丁文件相同，说明当前最上层就是本目录补丁。
                 * 这比解析 mountinfo 更可靠（兼容覆盖挂载 id 较下层更小、以及测试硬链接）。 */
                if (file_exists(e->target, &tst) &&
                    tst.st_dev == pst.st_dev && tst.st_ino == pst.st_ino) {
                    e->mount_state = PATCH_MOUNT_SELF;
                    e->mounted = 1;
                    snprintf(e->mount_source, sizeof e->mount_source, "%.511s", ppath);
                } else {
                    char real_target[PATH_MAX];
                    const char *match_target = e->target;
                    if (realpath(e->target, real_target)) match_target = real_target;
                    const MountRec *top = top_mount_for(recs, rec_n, match_target);
                    if (top) {
                        resolve_source_path(recs, rec_n, top, e->mount_source, sizeof e->mount_source);
                        if (same_file_or_path(e->mount_source, ppath)) {
                            e->mount_state = PATCH_MOUNT_SELF;
                            e->mounted = 1;
                        } else {
                            e->mount_state = PATCH_MOUNT_OTHER;
                        }
                    }
                }
            }
            e->sha_ok = (sha256_file_hex(ppath, e->sha256) == 0);
            const char *factory = factory_sha256_lookup(base);
            e->factory_known = 0;
            e->factory_sha256[0] = 0;
            e->sha_match = -1;
            if (factory) {
                snprintf(e->factory_sha256, sizeof e->factory_sha256, "%s", factory);
                e->factory_known = 1;
                if (e->sha_ok) e->sha_match = (strcmp(e->sha256, e->factory_sha256) == 0) ? 1 : 0;
            }
            if (e->mount_state == PATCH_MOUNT_SELF) pm->mounted_n++;
            else if (e->mount_state == PATCH_MOUNT_OTHER) pm->other_n++;
            pm->n++;
        }
        closedir(d);
        free(recs);
        qsort(pm->items, (size_t)pm->n, sizeof pm->items[0], cmp_entry);
    }

    /* 目录打不开时也列出缺少项：点击复制时会尝试创建补丁目录 */
    for (size_t r = 0; r < sizeof REQUIRED_FILES / sizeof REQUIRED_FILES[0] &&
                       pm->missing_n < PATCH_REQUIRED_MAX; r++) {
        const char *req = REQUIRED_FILES[r];
        int found = 0;
        for (int i = 0; i < pm->n; i++) {
            char base[240];
            strip_patch_suffix(pm->items[i].file, base, sizeof base);
            if (strcmp(base, req) == 0) { found = 1; break; }
        }
        if (found) continue;
        PatchMissing *m = &pm->missing[pm->missing_n++];
        snprintf(m->name, sizeof m->name, "%s", req);
        resolve_target(req, m->source, sizeof m->source, &m->source_ok);
    }
}

static int ensure_dir_p(const char *dir)
{
    char path[512];
    snprintf(path, sizeof path, "%s", dir);
    if (!path[0]) { errno = EINVAL; return -1; }
    for (char *p = path + 1; *p; p++) {
        if (*p != '/') continue;
        *p = 0;
        if (mkdir(path, 0755) != 0 && errno != EEXIST) return -1;
        *p = '/';
    }
    if (mkdir(path, 0755) != 0 && errno != EEXIST) return -1;
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISDIR(st.st_mode)) { errno = ENOTDIR; return -1; }
    return 0;
}

static int copy_regular_file(const char *src, const char *dst, char *err, size_t errcap)
{
    int in = open(src, O_RDONLY | O_CLOEXEC);
    if (in < 0) {
        snprintf(err, errcap, "打开来源失败：%s", strerror(errno));
        return -1;
    }
    struct stat st;
    if (fstat(in, &st) != 0 || !S_ISREG(st.st_mode)) {
        snprintf(err, errcap, "来源不是常规文件");
        close(in);
        return -1;
    }
    char tmp[1024];
    snprintf(tmp, sizeof tmp, "%s.tmp.%ld", dst, (long)getpid());
    int out = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (out < 0) {
        snprintf(err, errcap, "创建补丁文件失败：%s", strerror(errno));
        close(in);
        return -1;
    }
    char buf[65536];
    ssize_t r;
    while ((r = read(in, buf, sizeof buf)) > 0) {
        char *p = buf;
        ssize_t left = r;
        while (left > 0) {
            ssize_t w = write(out, p, (size_t)left);
            if (w < 0) {
                if (errno == EINTR) continue;
                snprintf(err, errcap, "写入补丁文件失败：%s", strerror(errno));
                close(out); close(in); unlink(tmp);
                return -1;
            }
            p += w;
            left -= w;
        }
    }
    if (r < 0) {
        snprintf(err, errcap, "读取来源失败：%s", strerror(errno));
        close(out); close(in); unlink(tmp);
        return -1;
    }
    mode_t mode = st.st_mode & 0777;
    if (!mode) mode = 0644;
    (void)fchmod(out, mode);
    if (close(out) != 0) {
        snprintf(err, errcap, "关闭补丁文件失败：%s", strerror(errno));
        close(in); unlink(tmp);
        return -1;
    }
    close(in);
    if (rename(tmp, dst) != 0) {
        snprintf(err, errcap, "保存补丁文件失败：%s", strerror(errno));
        unlink(tmp);
        return -1;
    }
    return 0;
}

int patch_mounts_copy_missing(PatchMounts *pm, int *copied_n, char *err, size_t errcap)
{
    int copied = 0, failed = 0;
    char first_err[400];
    first_err[0] = 0;
    if (err && errcap) err[0] = 0;
    if (copied_n) *copied_n = 0;

    if (pm->missing_n > 0 && ensure_dir_p(pm->dir) != 0) {
        snprintf(err, errcap, "创建补丁目录失败：%s", strerror(errno));
        patch_mounts_scan(pm);
        return -1;
    }
    for (int i = 0; i < pm->missing_n; i++) {
        PatchMissing *m = &pm->missing[i];
        if (!m->source_ok) {
            failed++;
            if (!first_err[0])
                snprintf(first_err, sizeof first_err, "系统文件不存在：%s", m->name);
            continue;
        }
        char dst[768], plain[768], cerr[120];
        snprintf(dst, sizeof dst, "%s/%s.patch", pm->dir, m->name);
        snprintf(plain, sizeof plain, "%s/%s", pm->dir, m->name);
        if (access(dst, F_OK) == 0 || access(plain, F_OK) == 0) continue;
        if (copy_regular_file(m->source, dst, cerr, sizeof cerr) != 0) {
            failed++;
            if (!first_err[0])
                snprintf(first_err, sizeof first_err, "%s：%s", m->name, cerr);
            continue;
        }
        fprintf(stderr, "patchmanagerd: copy %s -> %s ok\n", m->source, dst);
        copied++;
    }
    patch_mounts_scan(pm);
    if (copied_n) *copied_n = copied;
    if (failed > 0) {
        snprintf(err, errcap, "已复制 %d 个，%d 个失败：%s", copied, failed, first_err);
        return -1;
    }
    return 0;
}

int patch_mount_bind(const char *patch_path, const char *target, char *err, size_t errcap)
{
    struct stat pst, tst;
    if (stat(patch_path, &pst) != 0) {
        snprintf(err, errcap, "挂载失败：补丁文件不存在");
        return -1;
    }
    if (stat(target, &tst) != 0) {
        snprintf(err, errcap, "挂载失败：目标文件不存在");
        return -1;
    }
    if (pst.st_dev == tst.st_dev && pst.st_ino == tst.st_ino) return 0;   /* 已挂载 */

    /* 1) 权限对齐：bind 挂载保留源文件权限；补丁目录文件常是 644，而 QtCar/QtCarServer
     *    等目标要求可执行。先按目标当前权限位 chmod 补丁文件，避免重启 QtCar 时
     *    minijail execve 报 Permission denied (status 126) 导致服务反复失败。 */
    mode_t tmode = tst.st_mode & 0777;
    if ((pst.st_mode & 0777) != tmode) {
        if (chmod(patch_path, tmode) != 0) {
            int e = errno;
            snprintf(err, errcap, "设置补丁文件权限失败：%s", strerror(e));
            return -1;
        }
        stat(patch_path, &pst);
    }

    if (mount(patch_path, target, NULL, MS_BIND, NULL) != 0) {
        int e = errno;
        snprintf(err, errcap, "挂载失败：%s", strerror(e));
        return -1;
    }
    /* 2) /var 分区本身是 noexec，bind 会继承 noexec，导致目标无法执行；
     *    用 remount,bind 去掉 noexec（保留 nosuid/nodev），否则重启 QtCar 卡在 126。 */
    if (mount(NULL, target, NULL, MS_REMOUNT | MS_BIND | MS_NOSUID | MS_NODEV, NULL) != 0) {
        int e = errno;
        umount2(target, MNT_DETACH);
        snprintf(err, errcap, "挂载后清除 noexec 失败：%s", strerror(e));
        return -1;
    }
    /* 回读校验：目标文件应变成补丁文件本身 */
    if (stat(target, &tst) != 0 || tst.st_dev != pst.st_dev || tst.st_ino != pst.st_ino) {
        umount2(target, MNT_DETACH);
        snprintf(err, errcap, "挂载后校验失败：目标文件未变化");
        return -1;
    }
    return 0;
}

int patch_mount_unbind(const char *target, char *err, size_t errcap)
{
    if (umount2(target, 0) != 0 && umount2(target, MNT_DETACH) != 0) {
        int e = errno;
        snprintf(err, errcap, "卸载失败：%s", strerror(e));
        return -1;
    }
    return 0;
}

int patch_mount_unbind_all(const char *target, char *err, size_t errcap)
{
    int removed = 0;
    for (int i = 0; i < 16; i++) {
        if (umount2(target, 0) == 0) { removed++; continue; }
        int e1 = errno;
        if (e1 == EINVAL || e1 == ENOENT) break;
        if (umount2(target, MNT_DETACH) == 0) { removed++; continue; }
        int e2 = errno;
        if (e2 == EINVAL || e2 == ENOENT) break;
        if (removed) break;   /* 已移除部分层，剩余层交给后续重试 */
        snprintf(err, errcap, "卸载失败：%s", strerror(e2));
        return -1;
    }
    if (!removed) {
        snprintf(err, errcap, "卸载失败：目标没有挂载");
        return -1;
    }
    return 0;
}
