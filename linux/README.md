# Blink for Linux (X11 / XFCE)

Lightweight, offline 20-20-20 eye break reminder written in **C11**, **GTK3**, **GLib**, and **Cairo**.

## Screenshots

<p align="center">
  <img src="docs/screenshots/break-overlay.png" alt="Blink full-screen break overlay" width="100%" />
</p>

| Pre-break warning | Settings | Stats |
| :---: | :---: | :---: |
| <img src="docs/screenshots/pre-break-warning.png" alt="Blink pre-break warning toast" /> | <img src="docs/screenshots/settings.png" alt="Blink Settings window" width="260" /> | <img src="docs/screenshots/stats.png" alt="Blink Stats window" width="290" /> |

## Features

- **20-20-20 cycle** — pure C11 monotonic timer (`CLOCK_MONOTONIC`) with `CLOCK_BOOTTIME` suspend-gap guard.
- **Full-screen multi-monitor overlay** — `#0f1115` dark theme bundled via GResource, `#4db6ac` teal accent, tabular countdown, animated Cairo progress ring, fade in/out, responsive scaling, and RandR hotplug handling. Zero windows or redraw timers kept while hidden.
- **Never traps input** — no keyboard/pointer grabs and no `override-redirect`; `Esc` always dismisses, even in strict mode.
- **Activity awareness** — XScreenSaver idle pause (2 min) / reset (5 min), fullscreen deferral (`_NET_WM_STATE_FULLSCREEN`), screen-lock pause, and suspend reset.
- **Local config & stats** — `~/.config/blink/config.ini` (`GKeyFile`, safe fallback) and `~/.local/share/blink/stats.csv` with lazy Today / 7-day / 30-day windows.

## Build & Install

```bash
# Manjaro / Arch (recommended — tracked by pacman)
BUILDDIR=/tmp/blink-pkg PKGDEST=/tmp/blink-pkg SRCDEST=/tmp/blink-pkg makepkg -si

# Any Linux distro (Meson)
meson setup build --buildtype=release --prefix=/usr
meson compile -C build
meson test -C build --print-errorlogs -v
sudo meson install -C build
```

See the root [README.md](../README.md) for prebuilt downloads (`.pkg.tar.zst`, `.AppImage`, `.flatpak`, `.snap`, `.tar.gz`), CLI flags, and benchmarks.

## Remote control from the terminal

While Blink is running, these commands control the running instance through the existing single-instance mechanism, so they work well from XFCE keyboard shortcuts and scripts:

```bash
blink --status        # print state and remaining time, e.g. work 14:32
blink --pause         # pause until resumed
blink --pause 30      # pause for 30 minutes
blink --resume        # resume the timer
blink --break-now     # start a break immediately
```

When no instance is running, the command exits with a helpful message instead of starting a new copy.

## Break automation hooks

You can run optional local commands when a break starts and ends via **Settings** or `~/.config/blink/config.ini` under `[blink]`:

```ini
[blink]
on_break_start=playerctl pause
on_break_end=playerctl play
```

Other safe examples:

- **Pause notifications with Dunst:**
  - `on_break_start=dunstctl set-paused true`
  - `on_break_end=dunstctl set-paused false`
- **Run a custom script (remember `chmod +x`):**
  - `on_break_start=/home/you/.local/bin/blink-start.sh`
  - `on_break_end=/home/you/.local/bin/blink-end.sh`

Commands are parsed directly into arguments (no shell is invoked), run asynchronously with a 5-second timeout so a slow or failing command cannot freeze the break overlay, and inherit your environment with these extra variables:

- `BLINK_EVENT` — `break_start` or `break_end`
- `BLINK_BREAK_SECONDS` — duration of the break in seconds (e.g. `20`)
- `BLINK_BREAK_TYPE` — `eye` or `movement`

> **Security note:** Both settings are empty and disabled by default. Any command you configure executes with your user account's permissions. Only configure commands and scripts you trust.

## Wayland

Wayland sessions use optional layer shell support when the compositor provides it, with a regular fullscreen fallback otherwise. See [WAYLAND.md](WAYLAND.md) for compositor behavior, build options, known limits, and manual testing.

## License

MIT — see [LICENSE](LICENSE).
