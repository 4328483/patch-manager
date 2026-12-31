/* touchinfo — print evdev abs range / capabilities for a device. */
#include <linux/input.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void show_abs(int fd, int code, const char *name)
{
    struct input_absinfo a;
    memset(&a, 0, sizeof a);
    if (ioctl(fd, EVIOCGABS(code), &a) == 0)
        printf("  %s: value=%d min=%d max=%d fuzz=%d flat=%d res=%d\n",
               name, a.value, a.minimum, a.maximum, a.fuzz, a.flat, a.resolution);
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s /dev/input/eventN\n", argv[0]); return 2; }
    int fd = open(argv[1], O_RDONLY | O_NONBLOCK);
    if (fd < 0) { perror("open"); return 1; }
    char name[256] = "";
    ioctl(fd, EVIOCGNAME(sizeof name - 1), name);
    printf("name: %s\n", name);
    unsigned long bits[8];
    memset(bits, 0, sizeof bits);
    ioctl(fd, EVIOCGBIT(EV_ABS, sizeof bits), bits);
    printf("  abs bits: ");
    for (int i = 0; i < 64; i++) if (bits[i / (8 * sizeof(long))] & (1UL << (i % (8 * sizeof(long))))) printf("%d ", i);
    printf("\n");
    show_abs(fd, ABS_X, "ABS_X");
    show_abs(fd, ABS_Y, "ABS_Y");
    show_abs(fd, ABS_MT_POSITION_X, "ABS_MT_POSITION_X");
    show_abs(fd, ABS_MT_POSITION_Y, "ABS_MT_POSITION_Y");
    show_abs(fd, ABS_MT_TRACKING_ID, "ABS_MT_TRACKING_ID");
    show_abs(fd, ABS_MT_SLOT, "ABS_MT_SLOT");
    close(fd);
    return 0;
}