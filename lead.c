/* lead: sits between one mouse and the desktop and cancels a game camera's own smoothing.
 *
 * The maths is in filter.h.
 *
 *   lead DEVICE       then one command per line on stdin:
 *     on TAU FAST SLOW SPREAD LO HI    start (times in ms, LO and HI are hand speeds in counts per ms)
 *     off                              pass every movement through untouched
 *     cur                              the desktop says the cursor just moved, so a menu is open: rest until the camera is back
 *     quit
 *
 * The mouse is only taken while this runs. If it stops or crashes, Linux hands the mouse straight back.
 * It knows nothing about any game: it doesn't read, write or touch one. */
#include <errno.h>
#include <fcntl.h>
#include <libevdev/libevdev-uinput.h>
#include <libevdev/libevdev.h>
#include <poll.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/timerfd.h>
#include <time.h>
#include <unistd.h>

#include "filter.h"

#define WAKE_COUNTS 30.0     /* after a menu: this much movement, */
#define WAKE_MS 70.0         /* over this long, with a still cursor, means the camera is back */

static double tau_wanted; /* what tau goes back to after a rest */
static bool resting;
static double cursor_seen = -1e9, moving_since, moved_far;
static volatile sig_atomic_t stop;

static void on_signal(int s) { (void)s; stop = 1; }

static double now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static bool button_held(int fd) {
    unsigned char keys[KEY_MAX / 8 + 1] = {0};
    if (ioctl(fd, EVIOCGKEY(sizeof keys), keys) < 0) return false;
    for (int b = BTN_MOUSE; b < BTN_MOUSE + 16; b++)
        if (keys[b / 8] >> (b % 8) & 1) return true;
    return false;
}

/* never take the mouse in the middle of a click: the desktop would miss the release and keep dragging */
static bool take_mouse(struct libevdev *dev, int fd) {
    struct input_event e;
    while (!stop) {
        while (libevdev_next_event(dev, LIBEVDEV_READ_FLAG_NORMAL, &e) >= 0) {}
        if (!button_held(fd)) {
            if (libevdev_grab(dev, LIBEVDEV_GRAB) < 0) return false;
            if (!button_held(fd)) return true;
            libevdev_grab(dev, LIBEVDEV_UNGRAB);
        }
        usleep(20000);
    }
    return false;
}

static void command(const char *line) {
    double t, f, s, sp, lo, hi;
    if (sscanf(line, "on %lf %lf %lf %lf %lf %lf", &t, &f, &s, &sp, &lo, &hi) == 6 && t > 0 && t <= 100 && f >= 3 && f <= t && s >= f && s <= t && sp >= 0 &&
        sp <= 20 && lo >= 0 && hi > lo) {
        tau_wanted = t; tau = resting ? 0 : t; back[0] = f; back[1] = s; spread_ms = sp; speed_lo = lo; speed_hi = hi;
        printf("on\n");
    } else if (!strcmp(line, "off")) {
        tau_wanted = tau = 0;
        printf("off\n");
    } else if (!strcmp(line, "cur")) {
        cursor_seen = now_ms(); moved_far = 0; resting = true; tau = 0;
    }
    fflush(stdout);
}

/* false when it is time to stop */
static bool read_commands(void) {
    static char line[128];
    static size_t n;
    char b;
    while (poll(&(struct pollfd){0, POLLIN, 0}, 1, 0) > 0) {
        if (read(0, &b, 1) <= 0) return false;
        if (b != '\n') { if (n < sizeof line - 1) line[n++] = b; continue; }
        line[n] = 0; n = 0;
        if (!strcmp(line, "quit")) return false;
        command(line);
    }
    return true;
}

int main(int argc, char **argv) {
    if (argc < 2) return fprintf(stderr, "usage: lead DEVICE\n"), 2;
    int fd = open(argv[1], O_RDWR | O_NONBLOCK);
    struct libevdev *dev;
    struct libevdev_uinput *out;
    if (fd < 0 || libevdev_new_from_fd(fd, &dev) < 0) return perror(argv[1]), 1;
    char name[80]; /* the kernel cuts names at 80, and the end must survive: hazza_camera_fix.py looks for it */
    snprintf(name, sizeof name, "%.58s (hazza-camera-fix)", libevdev_get_name(dev));
    libevdev_set_name(dev, name);
    if (libevdev_uinput_create_from_device(dev, LIBEVDEV_UINPUT_OPEN_MANAGED, &out) < 0) return fprintf(stderr, "can't create the virtual mouse: no access to /dev/uinput\n"), 1;
    signal(SIGTERM, on_signal); signal(SIGINT, on_signal);
    prctl(PR_SET_PDEATHSIG, SIGTERM);
    printf("node %s\n", libevdev_uinput_get_devnode(out)); fflush(stdout);
    usleep(900000); /* let the desktop pick up the new mouse first */
    if (!take_mouse(dev, fd)) return fprintf(stderr, "can't take the mouse: is another mouse program using it?\n"), 1;

    prctl(PR_SET_TIMERSLACK, 1000ul, 0, 0, 0);
    sched_setscheduler(0, SCHED_FIFO, &(struct sched_param){.sched_priority = 5}); /* fine if refused */
    int timer = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK);
    const struct itimerspec tick = {{0, 500000}, {0, 500000}}, none = {0};
    bool ticking = false, moved = false;
    double in[2] = {0, 0}, last = now_ms();
    printf("ready\n"); fflush(stdout);

    while (!stop) {
        struct pollfd p[3] = {{fd, POLLIN, 0}, {0, POLLIN, 0}, {timer, POLLIN, 0}};
        if (poll(p, 3, -1) < 0) { if (errno == EINTR) continue; break; }
        if (p[0].revents & (POLLERR | POLLHUP | POLLNVAL)) break;
        if (p[1].revents && !read_commands()) break;
        if (p[2].revents) { unsigned long long n; (void)!read(timer, &n, sizeof n); }

        struct input_event e;
        int rc;
        while ((rc = libevdev_next_event(dev, LIBEVDEV_READ_FLAG_NORMAL, &e)) >= 0) {
            if (rc == LIBEVDEV_READ_STATUS_SYNC) { /* events were lost: pass the repaired state on */
                while (libevdev_next_event(dev, LIBEVDEV_READ_FLAG_SYNC, &e) >= 0) libevdev_uinput_write_event(out, e.type, e.code, e.value);
                libevdev_uinput_write_event(out, EV_SYN, SYN_REPORT, 0);
                continue;
            }
            if (e.type == EV_REL && (e.code == REL_X || e.code == REL_Y)) { in[e.code] += e.value; moved = true; continue; }
            if (e.type == EV_SYN && e.code == SYN_REPORT && (moved || busy())) {
                double t = now_ms(), dt = t - last, counts = hypot(in[0], in[1]);
                last = t;
                if (resting && moved) {
                    if (moved_far == 0) moving_since = t;
                    moved_far += counts;
                    if (moved_far >= WAKE_COUNTS && t - moving_since > WAKE_MS && t - cursor_seen > WAKE_MS) { resting = false; tau = tau_wanted; }
                }
                int send[2];
                hand_moved(in, dt, send);
                for (int i = 0; i < 2; i++) {
                    if (send[i]) libevdev_uinput_write_event(out, EV_REL, i, send[i]);
                    in[i] = 0;
                }
                moved = false;
            }
            libevdev_uinput_write_event(out, e.type, e.code, e.value);
        }
        if (rc == -ENODEV) break; /* unplugged */

        if (p[2].revents && busy()) { /* the hand is still: keep giving back what is owed */
            double t = now_ms();
            int send[2];
            hand_still(t - last, send);
            last = t;
            for (int i = 0; i < 2; i++)
                if (send[i]) libevdev_uinput_write_event(out, EV_REL, i, send[i]);
            if (send[0] || send[1]) libevdev_uinput_write_event(out, EV_SYN, SYN_REPORT, 0);
        }
        if (busy() != ticking) {
            ticking = !ticking;
            if (!ticking) settle();
            timerfd_settime(timer, 0, ticking ? &tick : &none, NULL);
        }
        if (!ticking) last = now_ms();
    }
    libevdev_grab(dev, LIBEVDEV_UNGRAB);
    libevdev_uinput_destroy(out);
    return 0;
}
