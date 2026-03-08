/* barr - configuration */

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
