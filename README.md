# Attack Shark R5 Ultra Battery Monitor (Linux)

> **Language:** English (default) | [Українська](README.uk.md)

A lightweight system tray & CLI battery monitor written in **[Blood](https://blood-lang.org/)** for the **Attack Shark R5 Ultra** (`373e:0047`) wireless mouse on Linux (Arch Linux, Wayland/Hyprland, KDE, GNOME, XFCE, and most Linux distributions).

![Attack Shark R5 Ultra tray preview](assets/tray-preview.png)

## Features

- **System Tray Icon (`--tray`)**:
  - Pure-white custom icon: mouse silhouette with a tucked horizontal Android 17-style battery capsule underneath.
  - 8 discrete charge levels, charging bolt indicator, and calm sleep (`zZ`) state.
  - Hover tooltip & tray menu showing exact battery percentage and state (as pictured above).
  - **Single-instance lock**: uses `flock` (`$XDG_RUNTIME_DIR/r5-battery-tray.lock`) so duplicate tray icons cannot be spawned.
  - **15-second mouse sleep & boot handling**: ignores unsynced `0%` dongle replies and remembers the last known battery percentage (in memory and `~/.cache/r5-battery/last_charge`) instead of showing "disconnected" when the mouse enters idle sleep.
- **CLI & Status Bar Modes**:
  - Default one-shot terminal output with progress bar
  - `--watch` / `-w`: live terminal monitor
  - `--json`: machine-readable JSON output
  - `--waybar`: Waybar custom module JSON output
  - `--raw`: raw 65-byte HID feature report hex dump

## Built With

- **[Blood](https://blood-lang.org/)** (`0.0.24`) — core application logic, `/sys/class/hidraw` device discovery, HID feature report parsing, CLI, caching, and SVG icon generation.
- **C11 FFI helpers** (`c_src/`):
  - `hidraw_helper.c` — Linux `ioctl` (`HIDIOCSFEATURE` / `HIDIOCGFEATURE` via `<linux/hidraw.h>`).
  - `tray_helper.c` — runtime `dlopen` bindings for `libayatana-appindicator3` (or `libappindicator3`), `libgtk-3`, `libgobject-2.0`, `libcairo`, and `librsvg-2`, plus single-instance `flock` locking (no compile-time GTK header dependencies).

## Quick Start (Prebuilt Binary)

1. Download the standalone `r5-battery` binary from the [latest GitHub Release](../../releases/latest) (compiled for `x86_64` Linux, dynamically linked only against `libc.so.6`).
2. Make it executable and place it where you want (for example `~/.local/bin/r5-battery` or `~/.config/hypr/custom/r5-battery`):
   ```bash
   chmod +x r5-battery
   ```
3. Install the `udev` rule so non-root users can read/write `/dev/hidraw*`:
   ```bash
   ./install-udev.sh
   ```
   *(If permissions do not update immediately, unplug and replug the 2.4GHz USB receiver.)*
4. Install runtime libraries for `--tray` (on Arch Linux):
   ```bash
   sudo pacman -S libayatana-appindicator gtk3 librsvg cairo
   ```

## Build From Source

### Requirements

- `blood` (`0.0.24+`)
- `clang` (`16+`) and Linux kernel headers (`linux-api-headers` on Arch)
- Runtime (only for `--tray`): `libayatana-appindicator` (or `libappindicator-gtk3`), `gtk3`, `librsvg`, and `cairo` (optional, for crisp 64×64 PNG rendering; falls back to SVG)

```bash
blood check
blood test
blood build r5_battery.main -o r5-battery

# Optional: install binary into PATH
install -Dm755 r5-battery ~/.local/bin/r5-battery
```

## Usage

```bash
# Run in system tray (recommended)
r5-battery --tray

# One-shot CLI check
r5-battery

# Live terminal monitor (refresh every 2s by default)
r5-battery --watch
r5-battery --watch --interval 5000

# JSON output (scripts / Polybar / Eww)
r5-battery --json

# Waybar-compatible JSON
r5-battery --waybar
```

## Autostart in Hyprland (Lua Config)

`r5-battery --tray` does not start automatically with the system, so add it to your Hyprland autostart.

If you use a Lua-based Hyprland config (`hyprlua` / `dots-hyprland`) and place the binary inside `~/.config/hypr/custom/r5-battery`, add the following to `~/.config/hypr/custom/execs.lua`:

```lua
hl.on("hyprland.start", function()
    hl.exec_cmd("$HOME/.config/hypr/custom/r5-battery --tray")
end)
```

*(If you placed `r5-battery` in your `$PATH`, e.g. `~/.local/bin/r5-battery`, you can use `hl.exec_cmd("r5-battery --tray")` instead.)*

### Alternative: XDG Autostart (`.desktop` file)

```bash
install -Dm644 r5-battery-tray.desktop ~/.config/autostart/r5-battery-tray.desktop
```

## Supported Hardware

Currently targets **Attack Shark R5 Ultra** (`373e:0047` 2.4GHz receiver) using the 64-byte vendor feature report (`0x83`). Other mice sharing the exact same OEM `0x83` protocol (e.g. certain Attack Shark / Lamzu / WLmouse models) can be supported by adding their `VID:PID` in `hid.blood` and `70-attackshark-r5-ultra.rules`.

## License

Licensed under the [MIT License](LICENSE) — © 2026 N0bra1n. You are free to use, modify, and redistribute this code as long as you include the original copyright notice and credit the author.
