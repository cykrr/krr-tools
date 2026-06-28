/*
 * kbdd — Keyboard Dock Daemon
 *
 * Monitors /dev/input/ for a USB keyboard dock being connected or
 * disconnected and automatically switches display orientation + toggles
 * an on-screen keyboard.
 *
 * Usage:  kbdd            # run as daemon (use `exec` in sway config)
 *         kbdd -d         # dry-run / debug (print what would be done)
 *
 * Build:  gcc -O3 -march=native -Wall -Wextra -I. kbdd/kbdd.c -o build/kbdd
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

#include "config.h"

/* ────────────────────────────────────────────────────────────────────
 *  Configuration  (override these in config.h)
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

/* swaymsg binary (must be on PATH, or give absolute) */
#ifndef SWAYMSG
#define SWAYMSG "swaymsg"
#endif

#ifndef NOTIFY_SEND
#define NOTIFY_SEND "notify-send"
#endif

#ifndef OSK_BIN
#define OSK_BIN "/usr/bin/wvkbd-mobintl"
#endif

/* Log file for debugging the on-screen keyboard (empty = no log) */
#ifndef KBDD_LOG
#define KBDD_LOG "/tmp/kbdd.log"
#endif

/* Display orientation transforms (Sway rotations)
 *   0   = normal (no rotation)
 *   90  = 90° clockwise
 *   180 = 180°
 *   270 = 90° counter-clockwise (or 270° clockwise)
 *
 * If your screen is upside-down or sideways, tweak these two values.
 * Tip: use `swaymsg output DSI-1 transform 90` etc. to find the right ones.
 */
#ifndef TRANSFORM_DOCKED
#define TRANSFORM_DOCKED 0        /* landscape when keyboard plugged */
#endif
#ifndef TRANSFORM_UNDOCKED
#define TRANSFORM_UNDOCKED 90     /* portrait when keyboard unplugged */
#endif

/* Startup delay in ms — lets udev settle before initial detection */
#ifndef STARTUP_DELAY_MS
#define STARTUP_DELAY_MS 500
#endif

/* ────────────────────────────────────────────────────────────────────
 *  Notifications (toggle at compile time)
 * ──────────────────────────────────────────────────────────────────── */

#ifndef ENABLE_NOTIFICATIONS
#define ENABLE_NOTIFICATIONS 1
#endif

#if ENABLE_NOTIFICATIONS
static void
notify(const char *summary, const char *body)
{
    pid_t pid = fork();
    if (pid == 0) {
        execlp(NOTIFY_SEND, NOTIFY_SEND,
               "--app-name=kbdd",
               "--urgency=low",
               "--expire-time=3000",
               summary, body, (char *)NULL);
        _exit(127);
    }
}
#else
static void
notify(const char *summary, const char *body)
{
    (void)summary;
    (void)body;
}
#endif

/* ────────────────────────────────────────────────────────────────────
 *  State
 * ──────────────────────────────────────────────────────────────────── */

static int kb_connected = -1;   /* -1 = unknown, 0 = no, 1 = yes */
static pid_t osk_pid = 0;

/* ────────────────────────────────────────────────────────────────────
 *  Helpers
 * ──────────────────────────────────────────────────────────────────── */

static int
check_keyboard(void)
{
    DIR *dir = opendir(INPUT_BY_ID);
    if (!dir) return 0;

    struct dirent *e;
    int found = 0;
    while ((e = readdir(dir)) != NULL) {
        if (strstr(e->d_name, KBD_VENDOR) &&
            strstr(e->d_name, KBD_PRODUCT)) {
            found = 1;
            break;
        }
    }
    closedir(dir);
    return found;
}

static void
run_cmd(const char *cmd)
{
    pid_t pid = fork();
    if (pid == 0) {
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
}

static void
start_osk(void)
{
    if (osk_pid > 0) {
        if (kill(osk_pid, 0) == 0)
            return;
        osk_pid = 0;
    }

    pid_t pid = fork();
    if (pid == 0) {
        /* Child: redirect stdout/stderr to log, then exec */
        const char *log = KBDD_LOG;
        if (log && log[0]) {
            int fd = open(log, O_WRONLY | O_CREAT | O_APPEND, 0644);
            if (fd >= 0) {
                dup2(fd, STDOUT_FILENO);
                dup2(fd, STDERR_FILENO);
                if (fd > STDERR_FILENO) close(fd);
            }
            /* Stamp the log entry */
            dprintf(STDERR_FILENO, "\n--- kbdd: starting %s at %ld ---\n",
                    OSK_BIN, (long)time(NULL));
        }
        /* Ensure WAYLAND_DISPLAY is inherited from parent */
        execl(OSK_BIN, OSK_BIN, (char *)NULL);
        /* If exec fails, log it */
        if (log && log[0]) {
            int fd = open(log, O_WRONLY | O_CREAT | O_APPEND, 0644);
            if (fd >= 0) {
                dprintf(fd, "kbdd: exec failed: %m\n");
                close(fd);
            }
        }
        _exit(127);
    }
    if (pid > 0) {
        osk_pid = pid;
        notify("kbdd", "Virtual keyboard started");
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
    notify("kbdd", "Virtual keyboard stopped");
}

/* ────────────────────────────────────────────────────────────────────
 *  State transitions
 * ──────────────────────────────────────────────────────────────────── */

static void
transition_to_docked(void)
{
    if (kb_connected == 1)
        return;
    kb_connected = 1;

    char cmd[256];

    snprintf(cmd, sizeof(cmd),
             SWAYMSG " output " SWAY_OUTPUT " transform %d",
             TRANSFORM_DOCKED);
    run_cmd(cmd);

    stop_osk();
    notify("kbdd", "Keyboard docked — landscape mode");
}

static void
transition_to_undocked(void)
{
    if (kb_connected == 0)
        return;
    kb_connected = 0;

    char cmd[256];

    snprintf(cmd, sizeof(cmd),
             SWAYMSG " output " SWAY_OUTPUT " transform %d",
             TRANSFORM_UNDOCKED);
    run_cmd(cmd);

    start_osk();
    notify("kbdd", "Keyboard undocked — tablet mode");
}

/* ────────────────────────────────────────────────────────────────────
 *  Inotify setup
 * ──────────────────────────────────────────────────────────────────── */

static int
setup_inotify(void)
{
    int fd = inotify_init1(IN_NONBLOCK);
    if (fd < 0) {
        perror("inotify_init1");
        return -1;
    }

    if (inotify_add_watch(fd, INPUT_BY_ID,
                          IN_CREATE | IN_DELETE | IN_MOVED_TO | IN_MOVED_FROM |
                          IN_ATTRIB | IN_DONT_FOLLOW) < 0) {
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
 *  Initial state detection + sync
 *
 *  On startup we wait a short while for udev to finish populating
 *  /dev/input/by-id/, then detect the current keyboard state.
 * ──────────────────────────────────────────────────────────────────── */

static int
detect_initial_state(void)
{
    /* Give udev a moment to settle */
    struct timespec ts = {
        .tv_sec  = STARTUP_DELAY_MS / 1000,
        .tv_nsec = (STARTUP_DELAY_MS % 1000) * 1000000L
    };
    nanosleep(&ts, NULL);

    /* Retry a few times if by-id directory doesn't exist yet */
    for (int i = 0; i < 5; i++) {
        int present = check_keyboard();
        if (present) {
            notify("kbdd", "Startup: keyboard detected → docked mode");
            return 1;
        }
        /* Check if the directory even exists — if not, wait longer */
        struct stat st;
        if (stat(INPUT_BY_ID, &st) != 0) {
            ts.tv_sec = 0;
            ts.tv_nsec = 200000000L; /* 200ms */
            nanosleep(&ts, NULL);
            continue;
        }
        /* Directory exists, keyboard not found → undocked */
        break;
    }

    notify("kbdd", "Startup: no keyboard → tablet mode");
    return 0;
}

/* ────────────────────────────────────────────────────────────────────
 *  Main loop
 * ──────────────────────────────────────────────────────────────────── */

static volatile sig_atomic_t running = 1;

static void
handle_signal(int sig)
{
    (void)sig;
    running = 0;
}

int
main(void)
{
    /* Handle termination */
    struct sigaction sa = { .sa_handler = handle_signal };
    sigaction(SIGINT,  &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP,  &sa, NULL);

    /* Detect initial state and sync */
    int initial = detect_initial_state();
    if (initial) {
        kb_connected = 0;  /* force */
        transition_to_docked();
    } else {
        kb_connected = 1;  /* force */
        transition_to_undocked();
    }

    /* Set up inotify */
    int inot_fd = setup_inotify();
    if (inot_fd < 0) {
        /* Fallback: poll every second */
        while (running) {
            int now = check_keyboard();
            if (now != kb_connected) {
                if (now)
                    transition_to_docked();
                else
                    transition_to_undocked();
            }
            sleep(1);
        }
        return 0;
    }

    /* Event loop — hybrid: inotify for instant response + periodic poll
     * every 3s as a safety net for missed/raced events. */
    char buf[4096]
        __attribute__((aligned(__alignof__(struct inotify_event))));
    unsigned int poll_counter = 0;

    while (running) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(inot_fd, &rfds);

        struct timeval tv = {
            .tv_sec  = 0,
            .tv_usec = 250000  /* 250ms — responsive but low CPU */
        };

        int ret = select(inot_fd + 1, &rfds, NULL, NULL, &tv);
        if (ret < 0) {
            if (errno == EINTR)
                continue;
            break;
        }

        if (ret > 0) {
            /* Drain all available inotify events */
            ssize_t len;
            while ((len = read(inot_fd, buf, sizeof(buf))) > 0) {
                /* just consume — we'll re-check below */
            }
        }

        /* Periodic poll: throttle to every ~3s to catch missed events.
         * The 250ms select timeout means poll_counter hits 12 every 3s. */
        int do_check = (ret > 0);           /* inotify said something */
        if (++poll_counter >= 12) {          /* or 3s elapsed */
            poll_counter = 0;
            do_check = 1;
        }

        if (do_check) {
            int now = check_keyboard();
            if (now != kb_connected) {
                if (now)
                    transition_to_docked();
                else
                    transition_to_undocked();
            }
        }
    }

    /* Cleanup */
    close(inot_fd);
    stop_osk();

    return 0;
}
