# kbdd — Keyboard Dock Daemon

Part of [krr-tools](..).

Detects when a USB keyboard dock is connected/disconnected and
automatically switches between landscape+docked and portrait+tablet modes.

## How it works

1. Uses `inotify` on `/dev/input/by-id/` to detect device add/remove events
2. On each event, scans for the keyboard symlink (vendor + product string match)
3. On state change, runs `swaymsg` commands to rotate the display and
   launches/kills the on-screen keyboard

No polling, no external dependencies, no shell subprocesses for the detection loop.

## Sway integration

Add to your sway config:

```
exec ~/.local/bin/kbdd
```

Or add it to `autostart.config`:

```
exec --no-startup-id ~/.local/bin/kbdd
```

## Configuration

All settings are in `config.h` at the project root:

| Define | Default | Purpose |
|--------|---------|---------|
| `SWAY_OUTPUT` | `DSI-1` | Output name to rotate |
| `SQUEEKBOARD` | `/usr/bin/squeekboard` | On-screen keyboard binary |
| `KBD_VENDOR` | `Google_Inc._Hammer` | USB vendor string in `/dev/input/by-id/` |
| `KBD_PRODUCT` | `event-kbd` | Filename suffix to match |

To find your keyboard's vendor string:

```sh
ls /dev/input/by-id/ | grep -i kbd
```

Pick the string between `usb-` and the serial number (e.g. `Google_Inc._Hammer`).
