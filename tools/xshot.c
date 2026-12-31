/* xshot — grab an X11 window (by name substring, or root if none) and save PNG. */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Window find_by_name(Display *dpy, Window w, const char *sub)
{
    char *name = NULL;
    if (XFetchName(dpy, w, &name) && name) {
        int hit = strstr(name, sub) != NULL;
        XFree(name);
        if (hit) return w;
    }
    Window root, parent, *kids = NULL;
    unsigned int n = 0;
    if (XQueryTree(dpy, w, &root, &parent, &kids, &n)) {
        for (unsigned int i = 0; i < n; i++) {
            Window r = find_by_name(dpy, kids[i], sub);
            if (r) { if (kids) XFree(kids); return r; }
        }
        if (kids) XFree(kids);
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s out.png [winname] [x y w h]\n", argv[0]); return 2; }
    const char *out = argv[1];
    const char *sub = argc > 2 ? argv[2] : NULL;
    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) { fprintf(stderr, "xshot: cannot open display\n"); return 1; }
    Window root = DefaultRootWindow(dpy);
    Window target = sub ? find_by_name(dpy, root, sub) : root;
    if (!target) { fprintf(stderr, "xshot: window '%s' not found\n", sub); XCloseDisplay(dpy); return 1; }
    XWindowAttributes wa;
    if (!XGetWindowAttributes(dpy, target, &wa)) { fprintf(stderr, "xshot: XGetWindowAttributes failed\n"); return 1; }
    int x = 0, y = 0, w = wa.width, h = wa.height;
    if (argc >= 7) { x = atoi(argv[3]); y = atoi(argv[4]); w = atoi(argv[5]); h = atoi(argv[6]); }
    XImage *img = XGetImage(dpy, target, x, y, (unsigned)w, (unsigned)h, AllPlanes, ZPixmap);
    if (!img) { fprintf(stderr, "xshot: XGetImage failed\n"); XCloseDisplay(dpy); return 1; }
    unsigned char *buf = malloc((size_t)w * h * 3);
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            unsigned long p = XGetPixel(img, i, j);
            unsigned char r = (unsigned char)((p >> 16) & 0xFF);
            unsigned char g = (unsigned char)((p >> 8) & 0xFF);
            unsigned char b = (unsigned char)(p & 0xFF);
            buf[(j * w + i) * 3 + 0] = r;
            buf[(j * w + i) * 3 + 1] = g;
            buf[(j * w + i) * 3 + 2] = b;
        }
    FILE *fp = fopen(out, "wb");
    png_structp p = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info = png_create_info_struct(p);
    png_init_io(p, fp);
    png_set_IHDR(p, info, (png_uint_32)w, (png_uint_32)h, 8, PNG_COLOR_TYPE_RGB,
                 PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(p, info);
    for (int j = 0; j < h; j++) png_write_row(p, buf + (size_t)j * w * 3);
    png_write_end(p, NULL);
    fclose(fp);
    printf("xshot: target=0x%lx %dx%d -> %s\n", (unsigned long)target, w, h, out);
    free(buf);
    XDestroyImage(img);
    XCloseDisplay(dpy);
    return 0;
}