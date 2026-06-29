# krr-tools

A minimalist, high-performance C toolset for Linux tablets running Sway. 
Designed for maximum battery life and zero process-forking overhead.

## 🛠 The Tools

| Binary | Purpose | Logic |
| :--- | :--- | :--- |
| **`barr`** | **Status Daemon** | Continuous stream for `swaybar`. Handles time & battery telemetry. |
| **`batr`** | **Logic Gate** | High-speed battery check for `swayidle` (replacement for `onbat`). |
| **`kbdd`** | **Keyboard Dock Daemon** | Watches for keyboard dock/undock → rotates display + toggles virtual keyboard (wvkbd). |
| **`quicks`** | **Quick Settings Panel** | Swipe-down popup with rotation lock, brightness, volume, battery. |

## ⚡ Why C? (The "Peak" Advantage)
On a tablet, every CPU wake-up costs battery. 
- **Zero Forks:** Unlike shell scripts, these tools don't spawn sub-processes (`date`, `cat`, `grep`).
- **Memory Static:** No dynamic allocation (`malloc`). Constant, tiny RSS footprint.
- **Race to Sleep:** Optimized with `-O3 -march=native` to finish execution and let the CPU idle faster.

## ⚙️ Configuration
Settings are baked in at compile-time for efficiency. Edit `config.h` to set your `sysfs` paths, update intervals, and USB vendor/product strings for your keyboard.

```c
/* barr — battery paths */
#define BATT_CAP "/sys/class/power_supply/sbs-12-000b/capacity"
#define BATT_STA "/sys/class/power_supply/sbs-12-000b/status"
#define INTERVAL 5

/* kbdd — output & keyboard identifiers */
#define SWAY_OUTPUT "DSI-1"
#define SQUEEKBOARD "/usr/bin/squeekboard"
#define KBD_VENDOR "Google_Inc._Hammer"
#define KBD_PRODUCT "event-kbd"
```

## 🔧 Building

```sh
make          # builds ./build/{barr,batr,kbdd}
make install  # copies to ~/.local/bin/
```

## 🚀 Integration

### `barr` — swaybar status command
In your sway config's `bar { }` block:
```
status_command ~/.local/bin/barr
```

### `batr` — idle gate
Used as a condition in `swayidle` timeouts — only fires when on battery:
```
timeout 60 '~/.local/bin/batr && swaymsg "output * dpms off"'
```

### `kbdd` — auto-rotate + on-screen keyboard
Start it from your sway config:
```
exec ~/.local/bin/kbdd
```

It watches `/dev/input/by-id/` for the keyboard symlink. On disconnect it runs:
- `swaymsg output DSI-1 transform 90` (portrait)
- launches `wvkbd-mobintl` (virtual keyboard)

On reconnect it runs:
- `swaymsg output DSI-1 transform 0` (landscape)
- kills `wvkbd-mobintl`

## 📦 Dependencies

- **barr / batr:** No external dependencies (just `stdio`, `string`, `time`, `unistd`)
- **kbdd:** No external dependencies (just `stdio`, `stdlib`, `string`, `unistd`, `dirent`, `sys/inotify`, `signal`)
- All three use only Linux kernel syscalls + standard C library.

## 📝 License

MIT — do whatever you want with it.
