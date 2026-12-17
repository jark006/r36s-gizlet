#define _POSIX_C_SOURCE 200809L
#include "evdev.h"

#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int test_bit(const unsigned long *bits, int bit)
{
    return (bits[bit / (8 * sizeof(unsigned long))] >> (bit % (8 * sizeof(unsigned long)))) & 1ul;
}

static int is_gamepad(int fd, const char *path)
{
    unsigned long evbits[(EV_MAX / (8 * sizeof(unsigned long))) + 1];
    unsigned long keybits[(KEY_MAX / (8 * sizeof(unsigned long))) + 1];
    memset(evbits, 0, sizeof(evbits));
    memset(keybits, 0, sizeof(keybits));
    if (ioctl(fd, EVIOCGBIT(0, sizeof(evbits)), evbits) >= 0 &&
        ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keybits)), keybits) >= 0 &&
        test_bit(evbits, EV_KEY) &&
        (test_bit(keybits, BTN_SOUTH) || test_bit(keybits, BTN_EAST))) {
        return 1;
    }
    char name[128] = {0};
    if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) > 0) {
        if (strstr(name, "Gamepad") != NULL || strstr(name, "gamepad") != NULL ||
            strstr(name, "r36s_Gamepad") != NULL) {
            return 1;
        }
    }
    (void)path;
    return 0;
}

void ro_evdev_close(struct ro_evdev *dev)
{
    for (int i = 0; i < dev->count; i++) {
        if (dev->fds[i] >= 0) {
            close(dev->fds[i]);
        }
        dev->fds[i] = -1;
    }
    dev->count = 0;
}

void ro_evdev_open(struct ro_evdev *dev)
{
    dev->count = 0;
    for (int i = 0; i < 16; i++) {
        dev->fds[i] = -1;
        dev->last_hat_x[i] = 0;
        dev->last_hat_y[i] = 0;
    }
    for (int index = 0; index < 32 && dev->count < 16; index++) {
        char path[64];
        snprintf(path, sizeof(path), "/dev/input/event%d", index);
        int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) {
            continue;
        }
        if (!is_gamepad(fd, path)) {
            close(fd);
            continue;
        }
        dev->fds[dev->count++] = fd;
    }
}

void ro_evdev_rescan(struct ro_evdev *dev)
{
    ro_evdev_close(dev);
    ro_evdev_open(dev);
}

unsigned ro_evdev_poll(struct ro_evdev *dev)
{
    unsigned out = 0;
    for (int i = 0; i < dev->count; i++) {
        struct input_event ev;
        while (read(dev->fds[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
            if (ev.type == EV_KEY) {
                if (ev.value != 1) {
                    continue;
                }
                switch (ev.code) {
                case BTN_DPAD_UP:
                    out |= RO_PAD_UP;
                    break;
                case BTN_DPAD_DOWN:
                    out |= RO_PAD_DOWN;
                    break;
                case BTN_DPAD_LEFT:
                    out |= RO_PAD_LEFT;
                    break;
                case BTN_DPAD_RIGHT:
                    out |= RO_PAD_RIGHT;
                    break;
                case BTN_EAST:
                    out |= RO_PAD_EAST;
                    break;
                case BTN_SOUTH:
                    out |= RO_PAD_SOUTH;
                    break;
                case BTN_START:
                    out |= RO_PAD_START;
                    break;
                case BTN_SELECT:
                    out |= RO_PAD_SELECT;
                    break;
                default:
                    break;
                }
            } else if (ev.type == EV_ABS && ev.code == ABS_HAT0X) {
                dev->last_hat_x[i] = ev.value;
                if (ev.value < 0) {
                    out |= RO_PAD_LEFT;
                } else if (ev.value > 0) {
                    out |= RO_PAD_RIGHT;
                }
            } else if (ev.type == EV_ABS && ev.code == ABS_HAT0Y) {
                dev->last_hat_y[i] = ev.value;
                if (ev.value < 0) {
                    out |= RO_PAD_UP;
                } else if (ev.value > 0) {
                    out |= RO_PAD_DOWN;
                }
            }
        }
    }
    return out;
}
