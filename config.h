/* ────────────────────────────────────────────────────────────────────
 * krr-tools shared configuration
 *
 * Edit paths below to match your hardware.
 * ──────────────────────────────────────────────────────────────────── */

#include <stdio.h>
#include <stdlib.h>

/* ── barr (status bar) ────────────────────────────────────────────── */

/* Battery power-supply name: read from $BAT, defaulting to BAT0.
 * e.g. BAT="sbs-12-000b" barr */
#define BATT_NAME_DEFAULT "BAT0"

static inline const char *batt_name(void) {
    const char *name = getenv("BAT");
    return (name && *name) ? name : BATT_NAME_DEFAULT;
}

static inline const char *batt_path(const char *attr) {
    static char path[256];
    snprintf(path, sizeof(path), "/sys/class/power_supply/%s/%s",
             batt_name(), attr);
    return path;
}

/* Sysfs paths for your battery */
#define BATT_CAP batt_path("capacity")
#define BATT_STA batt_path("status")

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

/* Virtual keyboard binary */
#define OSK_BIN "/usr/bin/wvkbd-mobintl"

/* USB vendor string in /dev/input/by-id/ symlink names */
#define KBD_VENDOR "Google_Inc._Hammer"

/* Suffix for the keyboard event device (not the mouse/other interfaces) */
#define KBD_PRODUCT "event-kbd"

/* Display orientation transforms when keyboard is docked vs undocked.
 *
 *   0   = normal (no rotation)
 *   90  = 90° clockwise
 *   180 = 180°
 *   270 = 90° counter-clockwise
 */
#define TRANSFORM_DOCKED 270       /* landscape when keyboard plugged */
#define TRANSFORM_UNDOCKED 0       /* portrait when keyboard unplugged */

/* Startup delay in ms — lets udev settle before initial detection */
#define STARTUP_DELAY_MS 500

/* ── kbdd: accelerometer auto-rotation (when keyboard undocked) ───── */

/* Set to 0 to disable auto-rotation and stay at TRANSFORM_UNDOCKED */
#define ENABLE_AUTO_ROTATE 1

/* IIO device path for the accelerometer (fallback if auto-detect fails).
 * Find yours with:  for d in /sys/bus/iio/devices/iio:device*; do
 *                     echo "$d: $(cat $d/name)"; done
 */
#define ACCEL_DEV "/sys/devices/platform/soc/11012000.spi/spi_master/spi2/spi2.0/cros-ec-dev.1.auto/cros-ec-sensorhub.2.auto/cros-ec-accel.3.auto/iio:device5"

/* Device name to match when auto-detecting (leave empty to match
 * any device whose name contains "accel").
 * On Chrome OS devices this is typically "cros-ec-accel". */
#define ACCEL_NAME "cros-ec-accel"

/* Scale factor from raw → m/s² (cat <accel_dev>/scale) */
#define ACCEL_SCALE 0.001197100f

/* Minimum gravity component (m/s²) to trust a reading.
 * ~4 m/s² ≈ half-gravity, filters out noise/shake.
 */
#define ACCEL_THRESHOLD 4.0f

/* How often to poll accelerometer in tablet mode (milliseconds) */
#define ACCEL_POLL_MS 200

/* Number of consecutive matching reads before switching orientation.
 * Prevents rapid flipping when holding at 45° angles.
 */
#define ACCEL_DEBOUNCE 5

/* ─── Axis → transform mapping ──────────────────────────────────────
 *
 * When the device is held in a given orientation, one accelerometer axis
 * points upward (against gravity). The mapping below says:
 *
 *   "If the dominant axis is +Y → apply sway transform ..."
 *
 * Adjust these if your sensor is mounted at 90° to the display
 * (common on Chrome OS devices where the EC accel is on the base).
 * Check /tmp/kbdd.log to see which axis is dominant in each orientation.
 */
#define AXIS_PLUS_Y_TRANSFORM  270   /* landscape */
#define AXIS_MINUS_Y_TRANSFORM 90    /* landscape other side */
#define AXIS_PLUS_X_TRANSFORM  0     /* portrait normal */
#define AXIS_MINUS_X_TRANSFORM 180   /* portrait inverted */
