#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <libinput.h>
#include <libudev.h>
#include <linux/uinput.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>


static struct xkb_context* kbcontext = NULL;
static struct xkb_state*   kbstate   = NULL;
static struct xkb_keymap*  kbkeymap  = NULL;

void emit(int fd, int type, int code, int val)
{
        struct input_event ie;
        ie.type = type;
        ie.code = code;
        ie.value = val;
        ie.time.tv_sec = 0;
        ie.time.tv_usec = 0;
        write(fd, &ie, sizeof(ie));
}

void tap_f10(int fd) 
{
        emit(fd, EV_KEY, KEY_F10, 1);
        emit(fd, EV_SYN, SYN_REPORT, 0);
        emit(fd, EV_KEY, KEY_F10, 0);
        emit(fd, EV_SYN, SYN_REPORT, 0);
}

static int open_restricted(const char *path, int flags, void *user_data)
{
        int fd = open(path, flags);
        return fd < 0 ? -errno : fd;
}
 
static void close_restricted(int fd, void *user_data)
{
        close(fd);
}
 
const static struct libinput_interface interface = {
        .open_restricted = open_restricted,
        .close_restricted = close_restricted,
};
 
 
int main(void) {
        struct libinput *li;
        struct libinput_event *event;
        struct udev *udev;

        struct uinput_setup usetup;
        int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
        ioctl(fd, UI_SET_EVBIT, EV_KEY);
        ioctl(fd, UI_SET_KEYBIT, KEY_F10);

        memset(&usetup, 0, sizeof(usetup));
        usetup.id.bustype = BUS_USB;
        usetup.id.vendor = 0x1234;
        usetup.id.product = 0x5678;
        strcpy(usetup.name, "KETI KEYBOARD");

        ioctl(fd, UI_DEV_SETUP, &usetup);
        ioctl(fd, UI_DEV_CREATE);

        kbcontext = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
        if (kbcontext == NULL) {
            printf("failed xkb context\n");
            exit(4);
        }

        kbkeymap = xkb_keymap_new_from_names(kbcontext, NULL, XKB_MAP_COMPILE_NO_FLAGS);
        if (kbkeymap == NULL) {
            printf("failed xkb keymap\n");
            exit(5);
        }

        kbstate = xkb_state_new(kbkeymap);
        if (kbstate == NULL) {
            printf("failed xkb state\n");
            exit(6);
        }

        udev = udev_new();
        if (udev == NULL) {
            printf("failed to create udev context\n");
            exit(1);
        }
 
        li = libinput_udev_create_context(&interface, NULL, udev);
        if (li == NULL) {
            printf("failed to create libinput context\n");
            exit(2);
        }

        if (libinput_udev_assign_seat(li, "seat0") < 0) {
            printf("failed to assign seat\n");
            exit(3);
        };
 
        while (1) {
                struct pollfd pfd;
                int err;
                enum libinput_event_type type;
                struct libinput_event_keyboard *kbev;
                enum libinput_key_state kst;
                uint32_t scan;
                xkb_keysym_t key;

                pfd = (struct pollfd) {
                    .fd =  libinput_get_fd(li),
                    .events = POLLIN,
                    .revents = 0,
                };
                err = poll(&pfd, 1, -1);
                if (err < 0) {
                    printf("failed to poll\n");
                    exit(7);
                }

                err = libinput_dispatch(li);
                if (err < 0) {
                    printf("failed to dispatch event\n");
                    exit(8);
                }

                while ((event = libinput_get_event(li)) != NULL) {
                    type = libinput_event_get_type(event);
                    if (type != LIBINPUT_EVENT_KEYBOARD_KEY) goto end;

                    kbev = libinput_event_get_keyboard_event(event);
                    if (kbev == NULL) goto end;

                    kst = libinput_event_keyboard_get_key_state(kbev);
                    if (kst == LIBINPUT_KEY_STATE_RELEASED) goto end;

                    scan = libinput_event_keyboard_get_key(kbev);
                    key = xkb_state_key_get_one_sym(kbstate, scan + 8);
                    if (key == XKB_KEY_F9) {
                        sleep(5);
                        tap_f10(fd);
                    }

end:
                    libinput_event_destroy(event);
                }
        }
        ioctl(fd, UI_DEV_DESTROY);
        close(fd);
        libinput_unref(li);
        udev_unref(udev);
        return 0;
}
