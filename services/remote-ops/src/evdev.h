#ifndef REMOTE_OPS_EVDEV_H
#define REMOTE_OPS_EVDEV_H

/* Physical buttons read from Linux evdev gamepads on the handheld. */
enum ro_pad_button {
    RO_PAD_UP = 1u << 0,
    RO_PAD_DOWN = 1u << 1,
    RO_PAD_LEFT = 1u << 2,
    RO_PAD_RIGHT = 1u << 3,
    RO_PAD_EAST = 1u << 4,
    RO_PAD_SOUTH = 1u << 5,
    RO_PAD_START = 1u << 6,
    RO_PAD_SELECT = 1u << 7
};

struct ro_evdev {
    int fds[16];
    int count;
    int last_hat_x[16];
    int last_hat_y[16];
};

void ro_evdev_open(struct ro_evdev *dev);
void ro_evdev_close(struct ro_evdev *dev);
void ro_evdev_rescan(struct ro_evdev *dev);
unsigned ro_evdev_poll(struct ro_evdev *dev);

#endif
