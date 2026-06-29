/*
 * kbdd — Keyboard Dock Daemon + Auto-rotation
 *
 * Monitors /dev/input/ for a USB keyboard dock being connected or
 * disconnected. When the keyboard is undocked, reads the Chrome OS EC
 * accelerometer to auto-rotate the display and show/hide the virtual
 * keyboard based on orientation.
 *
 *   Keyboard plugged    → locked to landscape, no virtual keyboard
 *   Keyboard unplugged  → auto-rotate via accel, virtual keyboard in portrait
 *
 * Build:  gcc -O3 -march=native -Wall -Wextra -I. kbdd/kbdd.c -o build/kbdd -lm
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <dirent.h>
#include <errno.h>
#include <sys/inotify.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <time.h>
#include <stdarg.h>

/* Absolute value for floats (avoids -lm) */
static inline float ffabs(float x) { return x < 0.0f ? -x : x; }

#include "config.h"

/* ────────────────────────────────────────────────────────────────────
 *  Configuration defaults (override in config.h)
 * ──────────────────────────────────────────────────────────────────── */

#ifndef KBD_VENDOR
#define KBD_VENDOR "Google_Inc._Hammer"
#endif
#ifndef KBD_PRODUCT
#define KBD_PRODUCT "event-kbd"
#endif
#ifndef INPUT_BY_ID
#define INPUT_BY_ID "/dev/input/by-id"
#endif
#ifndef INPUT_DIR
#define INPUT_DIR   "/dev/input"
#endif
#ifndef SWAYMSG
#define SWAYMSG "swaymsg"
#endif
#ifndef NOTIFY_SEND
#define NOTIFY_SEND "notify-send"
#endif
#ifndef OSK_BIN
#define OSK_BIN "/usr/bin/wvkbd-mobintl"
#endif
#ifndef KBDD_LOG
#define KBDD_LOG "/tmp/kbdd.log"
#endif

/* Path to rotation-lock flag file. When this file exists, auto-rotation
 * is suspended and the display stays at its current transform. */
#ifndef ROTATION_LOCK_FILE
#define ROTATION_LOCK_FILE "/tmp/kbdd-rotation-lock"
#endif

/* ────────────────────────────────────────────────────────────────────
 *  Logging
 * ──────────────────────────────────────────────────────────────────── */

static void
log_msg(const char *fmt, ...)
{
    const char *log = KBDD_LOG;
    if (!log || !log[0]) return;

    int fd = open(log, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) return;

    char buf[512];
    int n = snprintf(buf, sizeof(buf), "[%ld] ", (long)time(NULL));
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf + n, sizeof(buf) - n, fmt, ap);
    va_end(ap);
    write(fd, buf, strlen(buf));
    close(fd);
}

/* ────────────────────────────────────────────────────────────────────
 *  Notifications
 * ──────────────────────────────────────────────────────────────────── */

#if defined(ENABLE_NOTIFICATIONS) && ENABLE_NOTIFICATIONS == 0
static void notify(const char *s, const char *b) { (void)s; (void)b; }
#else
static void
notify(const char *summary, const char *body)
{
    pid_t pid = fork();
    if (pid == 0) {
        execlp(NOTIFY_SEND, NOTIFY_SEND,
               "--app-name=kbdd", "--urgency=low",
               "--expire-time=3000", summary, body, (char *)NULL);
        _exit(127);
    }
}
#endif

/* ────────────────────────────────────────────────────────────────────
 *  State
 * ──────────────────────────────────────────────────────────────────── */

static int    kb_connected = -1;
static pid_t  osk_pid      = 0;
static int    current_transform = -1;
static int    portrait_kb_shown = 0;

/* ────────────────────────────────────────────────────────────────────
 *  Generic helpers
 * ──────────────────────────────────────────────────────────────────── */

static void
run_cmd(const char *cmd)
{
    log_msg("kbdd: run: %s\n", cmd);
    pid_t pid = fork();
    if (pid == 0) {
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
}

static int
check_keyboard(void)
{
    DIR *dir = opendir(INPUT_BY_ID);
    if (!dir) {
        log_msg("kbdd: check_keyboard: can't open %s (%m)\n", INPUT_BY_ID);
        return 0;
    }
    struct dirent *e;
    char found_name[256];
    int found = 0;
    while ((e = readdir(dir)) != NULL) {
        if (strstr(e->d_name, KBD_VENDOR) &&
            strstr(e->d_name, KBD_PRODUCT)) {
            strncpy(found_name, e->d_name, sizeof(found_name) - 1);
            found_name[sizeof(found_name) - 1] = '\0';
            found = 1;
            break;
        }
    }
    closedir(dir);
    if (found) {
        log_msg("kbdd: check_keyboard: FOUND (%s)\n", found_name);
        return 1;
    }
    log_msg("kbdd: check_keyboard: not found\n");
    return 0;
}

/* ────────────────────────────────────────────────────────────────────
 *  Virtual keyboard management
 * ──────────────────────────────────────────────────────────────────── */

static void
start_osk(void)
{
    if (osk_pid > 0) {
        if (kill(osk_pid, 0) == 0) {
            log_msg("kbdd: start_osk: already running (pid %d)\n", osk_pid);
            return;
        }
        osk_pid = 0;
    }
    pid_t pid = fork();
    if (pid == 0) {
        const char *log = KBDD_LOG;
        if (log && log[0]) {
            int fd = open(log, O_WRONLY | O_CREAT | O_APPEND, 0644);
            if (fd >= 0) {
                dup2(fd, STDOUT_FILENO);
                dup2(fd, STDERR_FILENO);
                if (fd > STDERR_FILENO) close(fd);
            }
        }
        execl(OSK_BIN, OSK_BIN, (char *)NULL);
        if (log && log[0]) {
            int fd = open(log, O_WRONLY | O_CREAT | O_APPEND, 0644);
            if (fd >= 0) {
                dprintf(fd, "kbdd: exec wvkbd failed: %m\n");
                close(fd);
            }
        }
        _exit(127);
    }
    if (pid > 0) {
        osk_pid = pid;
        portrait_kb_shown = 1;
        log_msg("kbdd: wvkbd started (pid %d)\n", pid);
        notify("kbdd", "Virtual keyboard shown");
    }
}

static void
stop_osk(void)
{
    if (osk_pid > 0) {
        kill(osk_pid, SIGTERM);
        usleep(100000);
        if (kill(osk_pid, 0) == 0)
            kill(osk_pid, SIGKILL);
        osk_pid = 0;
    }
    run_cmd("pkill -x wvkbd-mobintl 2>/dev/null");
    portrait_kb_shown = 0;
    log_msg("kbdd: wvkbd stopped\n");
    notify("kbdd", "Virtual keyboard hidden");
}

/* ────────────────────────────────────────────────────────────────────
 *  Display rotation
 * ──────────────────────────────────────────────────────────────────── */

static void
set_transform(int transform)
{
    if (transform == current_transform) {
        log_msg("kbdd: set_transform %d (already set, skip)\n", transform);
        return;
    }
    current_transform = transform;

    char cmd[128];
    snprintf(cmd, sizeof(cmd), SWAYMSG " output " SWAY_OUTPUT " transform %d", transform);
    log_msg("kbdd: set_transform → %d (%s)\n", transform, cmd);
    run_cmd(cmd);
}

/* ────────────────────────────────────────────────────────────────────
 *  Accelerometer orientation detection
 * ──────────────────────────────────────────────────────────────────── */

#if ENABLE_AUTO_ROTATE

/* Read a sysfs attribute from the accel device. Auto-detects the device
 * on first call by scanning /sys/bus/iio/devices/ for one whose `name`
 * matches ACCEL_NAME (e.g. "cros-ec-accel") and has in_accel_x_raw.
 * Falls back to the configured ACCEL_DEV path. */
static int
read_accel_raw(const char *attr)
{
    static char dev_path[256] = "";
    char path[384];

    if (dev_path[0] == '\0') {
        /* Scan /sys/bus/iio/devices/iio:device* for a matching accel */
        DIR *dir = opendir("/sys/bus/iio/devices");
        if (dir) {
            struct dirent *e;
            while ((e = readdir(dir)) != NULL) {
                if (strncmp(e->d_name, "iio:device", 10) != 0)
                    continue;

                /* Read the `name` file for this device */
                char name_path[320];
                snprintf(name_path, sizeof(name_path),
                         "/sys/bus/iio/devices/%s/name", e->d_name);
                int fd = open(name_path, O_RDONLY);
                if (fd < 0) continue;
                char name[64];
                int n = read(fd, name, sizeof(name) - 1);
                close(fd);
                if (n <= 0) continue;
                name[n] = '\0';
                /* Strip trailing newline */
                if (n > 0 && name[n-1] == '\n') name[n-1] = '\0';

                /* Match by configured name or check for "accel" */
                int match = 0;
#ifdef ACCEL_NAME
                if (ACCEL_NAME[0] && strcmp(name, ACCEL_NAME) == 0)
                    match = 1;
#else
                if (strstr(name, "accel") != NULL) match = 1;
#endif

                if (match) {
                    /* Verify it has acceleration axes */
                    char check[352];
                    snprintf(check, sizeof(check),
                             "/sys/bus/iio/devices/%s/in_accel_x_raw",
                             e->d_name);
                    if (access(check, F_OK) == 0) {
                        snprintf(dev_path, sizeof(dev_path),
                                 "/sys/bus/iio/devices/%s", e->d_name);
                        log_msg("accel: found %s at %s (name=%s)\n",
                                e->d_name, dev_path, name);
                        break;
                    }
                }
            }
            closedir(dir);
        }

        /* Fallback to configured path */
        if (dev_path[0] == '\0') {
            strncpy(dev_path, ACCEL_DEV, sizeof(dev_path) - 1);
            dev_path[sizeof(dev_path) - 1] = '\0';
            log_msg("accel: fallback to configured ACCEL_DEV %s\n", dev_path);
        }
    }

    snprintf(path, sizeof(path), "%s/%s", dev_path, attr);
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;

    char buf[32];
    int n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0) return 0;
    buf[n] = '\0';
    return atoi(buf);
}

static int
get_gravity(float *gx, float *gy, float *gz)
{
    int rx = read_accel_raw("in_accel_x_raw");
    int ry = read_accel_raw("in_accel_y_raw");
    int rz = read_accel_raw("in_accel_z_raw");

    log_msg("accel: raw x=%d y=%d z=%d\n", rx, ry, rz);

    *gx = (float)rx * ACCEL_SCALE;
    *gy = (float)ry * ACCEL_SCALE;
    *gz = (float)rz * ACCEL_SCALE;

    log_msg("accel: grav x=%.2f y=%.2f z=%.2f m/s²\n", *gx, *gy, *gz);

    if (rx == 0 && ry == 0 && rz == 0) {
        log_msg("accel: all zero — device node missing?\n");
        return -1;
    }
    return 0;
}

static int
detect_orientation(void)
{
    float gx, gy, gz;
    if (get_gravity(&gx, &gy, &gz) < 0) {
        log_msg("orient: get_gravity failed, keeping current\n");
        return current_transform;
    }

    float ax = ffabs(gx), ay = ffabs(gy), az = ffabs(gz);
    float maxg = (ax > ay) ? (ax > az ? ax : az) : (ay > az ? ay : az);

    log_msg("orient: ax=%.2f ay=%.2f az=%.2f maxg=%.2f thresh=%.1f\n",
            ax, ay, az, maxg, (double)ACCEL_THRESHOLD);

    if (maxg < ACCEL_THRESHOLD) {
        log_msg("orient: below threshold, keep current\n");
        return current_transform;
    }

    /* If Z is dominant (>2× next axis), device is flat — keep current */
    float next_xy = (ax > ay) ? ax : ay;
    if (az > ax && az > ay && az >= 2.0f * next_xy) {
        log_msg("orient: Z dominant (flat), keep current\n");
        return current_transform;
    }

    int t;
    if (ay >= ax) {
        t = (gy > 0) ? AXIS_PLUS_Y_TRANSFORM : AXIS_MINUS_Y_TRANSFORM;
        log_msg("orient: Y dominant (gy=%.2f) → transform %d\n", gy, t);
    } else {
        t = (gx > 0) ? AXIS_PLUS_X_TRANSFORM : AXIS_MINUS_X_TRANSFORM;
        log_msg("orient: X dominant (gx=%.2f) → transform %d\n", gx, t);
    }
    return t;
}
#endif /* ENABLE_AUTO_ROTATE */

/* ────────────────────────────────────────────────────────────────────
 *  High-level transitions
 * ──────────────────────────────────────────────────────────────────── */

static void
transition_to_docked(void)
{
    if (kb_connected == 1) return;
    kb_connected = 1;
    log_msg("=== transition → DOCKED ===\n");
    notify("kbdd", "Keyboard docked — landscape");
    set_transform(TRANSFORM_DOCKED);
    stop_osk();
}

static void
transition_to_undocked(void)
{
    if (kb_connected == 0) return;
    kb_connected = 0;
    log_msg("=== transition → UNDOCKED ===\n");
    notify("kbdd", "Keyboard undocked — tablet mode");
    /* Don't force any rotation — the main loop's accelerometer polling
     * will pick up the current orientation with proper debounce. */
}

/* ────────────────────────────────────────────────────────────────────
 *  Inotify setup
 * ──────────────────────────────────────────────────────────────────── */

static int
setup_inotify(void)
{
    int fd = inotify_init1(IN_NONBLOCK);
    if (fd < 0) { perror("inotify_init1"); return -1; }

    if (inotify_add_watch(fd, INPUT_BY_ID,
                          IN_CREATE | IN_DELETE | IN_MOVED_TO | IN_MOVED_FROM |
                          IN_ATTRIB | IN_DONT_FOLLOW) < 0) {
        log_msg("inotify: can't watch %s, falling back to %s\n",
                INPUT_BY_ID, INPUT_DIR);
        if (inotify_add_watch(fd, INPUT_DIR,
                              IN_CREATE | IN_DELETE | IN_ATTRIB | IN_DONT_FOLLOW) < 0) {
            perror("inotify_add_watch");
            close(fd);
            return -1;
        }
    }
    return fd;
}

/* ────────────────────────────────────────────────────────────────────
 *  Initial state detection
 * ──────────────────────────────────────────────────────────────────── */

static int
detect_initial_state(void)
{
    struct timespec ts = {
        .tv_sec  = STARTUP_DELAY_MS / 1000,
        .tv_nsec = (STARTUP_DELAY_MS % 1000) * 1000000L
    };
    nanosleep(&ts, NULL);

    for (int i = 0; i < 5; i++) {
        log_msg("init: attempt %d\n", i + 1);
        if (check_keyboard()) {
            log_msg("init: keyboard detected → docked\n");
            return 1;
        }
        struct stat st;
        if (stat(INPUT_BY_ID, &st) != 0) {
            log_msg("init: %s not ready yet, retrying\n", INPUT_BY_ID);
            ts.tv_sec = 0;
            ts.tv_nsec = 200000000L;
            nanosleep(&ts, NULL);
            continue;
        }
        break;
    }
    log_msg("init: no keyboard found → tablet mode\n");
    return 0;
}

/* ────────────────────────────────────────────────────────────────────
 *  Main loop
 * ──────────────────────────────────────────────────────────────────── */

static volatile sig_atomic_t running = 1;

static void
handle_signal(int sig) { (void)sig; running = 0; }

int
main(void)
{
    struct sigaction sa = { .sa_handler = handle_signal };
    sigaction(SIGINT,  &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP,  &sa, NULL);

    /* Clear log on each start */
    const char *log = KBDD_LOG;
    if (log && log[0]) {
        int fd = open(log, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) close(fd);
    }

    log_msg("=== kbdd v1.0 starting ===\n");
    log_msg("ENABLE_AUTO_ROTATE=%d\n", ENABLE_AUTO_ROTATE);
    log_msg("ACCEL_DEV=%s\n", ACCEL_DEV);
    log_msg("ACCEL_SCALE=%f\n", (double)ACCEL_SCALE);
    log_msg("ACCEL_THRESHOLD=%.1f\n", (double)ACCEL_THRESHOLD);
    log_msg("ACCEL_POLL_MS=%d\n", ACCEL_POLL_MS);
    log_msg("ACCEL_DEBOUNCE=%d\n", ACCEL_DEBOUNCE);
    log_msg("TRANSFORM_DOCKED=%d\n", TRANSFORM_DOCKED);
    log_msg("TRANSFORM_UNDOCKED=%d\n", TRANSFORM_UNDOCKED);

    /* Detect initial state */
    int initial = detect_initial_state();
    if (initial) {
        kb_connected = 0;
        current_transform = -1;
        transition_to_docked();
    } else {
        kb_connected = 1;
        current_transform = -1;
        transition_to_undocked();
    }

    /* Set up inotify */
    int inot_fd = setup_inotify();

    /* Main event loop */
    int iterations = 0;
#if ENABLE_AUTO_ROTATE
    unsigned int poll_counter = 0;
    int orient_debounce = 0;
    int pending_transform = -1;
#endif

    while (running) {
        /* ─ inotify wait ─ */
        int inot_events = 0;
        if (inot_fd >= 0) {
            fd_set rfds;
            FD_ZERO(&rfds);
            FD_SET(inot_fd, &rfds);
            struct timeval tv = {
                .tv_sec  = 0,
#if ENABLE_AUTO_ROTATE
                .tv_usec = (ACCEL_POLL_MS % 1000) * 1000
#else
                .tv_usec = 250000
#endif
            };
            int ret = select(inot_fd + 1, &rfds, NULL, NULL, &tv);
            if (ret < 0) {
                if (errno == EINTR) continue;
                break;
            }
            if (ret > 0) {
                char buf[4096];
                ssize_t len;
                while ((len = read(inot_fd, buf, sizeof(buf))) > 0) {}
                inot_events = 1;
            }
        } else {
            usleep(250000);
        }

        /* ─ keyboard state check ─ */
        int poll_kb = inot_events;
#if ENABLE_AUTO_ROTATE
        if (++poll_counter >= (1000 / ACCEL_POLL_MS)) {
            poll_counter = 0;
            poll_kb = 1;
        }
#endif
        if (poll_kb) {
            int now_kb = check_keyboard();
            if (now_kb != kb_connected) {
                if (now_kb)
                    transition_to_docked();
                else
                    transition_to_undocked();
                continue;
            }
        }

        /* ─ accelerometer auto-rotation (only when undocked) ─ */
#if ENABLE_AUTO_ROTATE
        if (!kb_connected) {
            iterations++;

            /* Check rotation lock */
            if (access(ROTATION_LOCK_FILE, F_OK) == 0) {
                if (iterations % 50 == 0)
                    log_msg("main: rotation-locked, keeping %d\n",
                            current_transform);
                orient_debounce = 0;
                pending_transform = -1;
            } else {
                int t = detect_orientation();

                if (t >= 0 && t != current_transform) {
                    if (t == pending_transform) {
                        orient_debounce++;
                    } else {
                        pending_transform = t;
                        orient_debounce = 0;
                    }

                    if (orient_debounce >= ACCEL_DEBOUNCE) {
                        log_msg("main: applying transform %d\n", t);
                        set_transform(t);
                        orient_debounce = 0;
                        pending_transform = -1;

                        int is_portrait = (t == AXIS_PLUS_X_TRANSFORM ||
                                           t == AXIS_MINUS_X_TRANSFORM);
                        if (is_portrait && !portrait_kb_shown)
                            start_osk();
                        else if (!is_portrait && portrait_kb_shown)
                            stop_osk();
                    }
                } else {
                    orient_debounce = 0;
                    pending_transform = -1;
                }
            }

            if (iterations % 50 == 0)
                log_msg("main: alive iter=%d kb=%d t=%d osk=%d lock=%d\n",
                        iterations, kb_connected, current_transform, osk_pid,
                        access(ROTATION_LOCK_FILE, F_OK) == 0);
        }
#endif /* ENABLE_AUTO_ROTATE */
    }

    /* Cleanup */
    if (inot_fd >= 0) close(inot_fd);
    stop_osk();
    log_msg("=== kbdd exiting ===\n");
    return 0;
}
