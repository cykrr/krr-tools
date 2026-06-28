/* ────────────────────────────────────────────────────────────────────
 * krr-tools shared configuration
 *
 * Edit paths below to match your hardware.
 * ──────────────────────────────────────────────────────────────────── */

/* ── barr (status bar) ────────────────────────────────────────────── */

/* Sysfs paths for your battery */
#define BATT_CAP "/sys/class/power_supply/sbs-12-000b/capacity"
#define BATT_STA "/sys/class/power_supply/sbs-12-000b/status"

/* Update interval in seconds */
#define INTERVAL 5

/* Icons */
#define ICON_CHARGING    "⚡"
#define ICON_DISCHARGING ""

/* Status Bar Separator */
#define SEPARATOR " | "

/* Date Format (standard strftime syntax) */
#define TIME_FMT "%H:%M %d/%m/%Y"

/* ── kbdd (keyboard dock daemon) ──────────────────────────────────── */

/* Sway output to rotate (run `swaymsg -t get_outputs` to find yours) */
#define SWAY_OUTPUT "DSI-1"

/* The on-screen keyboard binary path */
#define OSK_BIN "/usr/bin/wvkbd-mobintl"

/* USB vendor string in /dev/input/by-id/ symlink names */
#define KBD_VENDOR "Google_Inc._Hammer"

/* Suffix for the keyboard event device (not the mouse/other interfaces) */
#define KBD_PRODUCT "event-kbd"

/* Display orientation transforms (Sway rotations)
 *
 *   0   = normal (no rotation)
 *   90  = 90° clockwise
 *   180 = 180°
 *   270 = 90° counter-clockwise
 *
 * If your display is natively portrait (e.g. 1200×1920):
 *   TRANSFORM_DOCKED = 90   (rotate to landscape when keyboard attached)
 *   TRANSFORM_UNDOCKED = 0  (native portrait in tablet mode)
 *
 * If it's already landscape and you need portrait in tablet mode,
 * swap them the other way. Tweak with:
 *   swaymsg output DSI-1 transform 90
 *   swaymsg output DSI-1 transform 270
 * to find the correct orientations.
 */
#define TRANSFORM_DOCKED 270       /* landscape when keyboard plugged */
#define TRANSFORM_UNDOCKED 0       /* portrait when keyboard unplugged */

/* Startup delay in ms — lets udev settle before initial detection */
#define STARTUP_DELAY_MS 500
