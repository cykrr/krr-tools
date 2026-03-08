# rr-tools

A minimalist, high-performance C toolset for Linux tablets running Sway. 
Designed for maximum battery life and zero process-forking overhead.

## 🛠 The Tools

| Binary | Purpose | Logic |
| :--- | :--- | :--- |
| **`barr`** | **Status Daemon** | Continuous stream for `swaybar`. Handles time & battery telemetry. |
| **`batr`** | **Logic Gate** | High-speed battery check for `swayidle` (replacement for `onbat`). |

## ⚡ Why C? (The "Peak" Advantage)
On a tablet, every CPU wake-up costs battery. 
- **Zero Forks:** Unlike shell scripts, these tools don't spawn sub-processes (`date`, `cat`, `grep`).
- **Memory Static:** No dynamic allocation (`malloc`). Constant, tiny RSS footprint.
- **Race to Sleep:** Optimized with `-O3 -march=native` to finish execution and let the CPU idle faster.

## ⚙️ Configuration
Settings are baked in at compile-time for efficiency. Edit `config.h` to set your `sysfs` paths and update intervals.

```c
/* config.h */
#define BATT_CAP "/sys/class/power_supply/sbs-12-000b/capacity"
#define INTERVAL 5
