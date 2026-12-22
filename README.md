<div align="center">
  <img src="data/icons/io.github.francescaclementine.blink.svg" width="88" height="88" alt="Blink icon" />
  <h1>Blink</h1>
  <p><strong>Lightweight 20-20-20 eye break reminder for Manjaro XFCE (X11).</strong></p>
  <p>
    <a href="https://github.com/francescaClementine/Blink/actions/workflows/ci.yml"><img src="https://github.com/francescaClementine/Blink/actions/workflows/ci.yml/badge.svg" alt="CI" /></a>
    <a href="https://github.com/francescaClementine/Blink/releases/latest"><img src="https://img.shields.io/github/v/release/francescaClementine/Blink" alt="Latest release" /></a>
    <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-4db6ac" alt="MIT License" /></a>
    <img src="https://img.shields.io/badge/platform-X11%20%2F%20XFCE-1f2937" alt="X11 / XFCE" />
  </p>
  <p>
    <a href="#screenshots">Screenshots</a> ·
    <a href="#features">Features</a> ·
    <a href="#install">Install</a> ·
    <a href="#testing">Testing</a> ·
    <a href="#usage">Usage</a> ·
    <a href="#benchmarks">Benchmarks</a>
  </p>
</div>

---

## Screenshots

![Blink full-screen break overlay](docs/screenshots/break-overlay.png)

| Pre-break warning | Settings | Stats |
| --- | --- | --- |
| ![Blink pre-break warning toast](docs/screenshots/pre-break-warning.png) | ![Blink Settings window](docs/screenshots/settings.png) | ![Blink Stats window](docs/screenshots/stats.png) |

---

## Features

- **20-20-20 cycle** — `CLOCK_MONOTONIC` state machine with a `CLOCK_BOOTTIME` suspend-gap guard.
- **Full-screen multi-monitor overlay** — dark theme (`#0f1115`, soft white text, `#4db6ac` teal accent) bundled via GResource; dynamic rule text, tabular-numeral countdown, frame-clock Cairo progress ring, fade in/out, responsive scaling, and RandR hotplug handling. Zero overlay windows or redraw timers kept while hidden.
- **Never traps input** — no keyboard/pointer grabs and no `override-redirect`. `Esc` and window close always dismiss, even in strict mode.
- **Activity aware** — pauses after 2 min idle and resets after 5 min idle (XScreenSaver); ignores idle and delays breaks for fullscreen windows (`_NET_WM_STATE_FULLSCREEN`); resets after suspend (`org.freedesktop.login1` + `CLOCK_BOOTTIME`); pauses on screen lock.
- **Warnings & tray** — bottom-right 10 s pre-break toast, optional 60 min stretch reminder (`org.freedesktop.Notifications`), and tray menu (`Pause`/`Resume`, `30 min`, `1 hour`, `Break now`, `Stats…`, `Settings…`, `Quit`).
- **Config & stats** — `~/.config/blink/config.ini` (`GKeyFile`, safe fallback on missing/corrupt files), optional sound, strict mode, autostart on login, and `~/.local/share/blink/stats.csv` with lazy `Today` / `7 days` windows.
- **Offline & lean** — zero network access, **9.8 MB** private RAM (`Pss` **12.2 MB**), **0.000%** steady-state idle CPU.

---

## Install

### Prebuilt release ([GitHub Releases](https://github.com/francescaClementine/Blink/releases/latest))

Each tagged release attaches:
- **Manjaro / Arch** (`blink-X.Y.Z-1-x86_64.pkg.tar.zst`): `sudo pacman -U blink-*.pkg.tar.zst`
- **AppImage** (`Blink-vX.Y.Z-x86_64.AppImage`): `chmod +x Blink-*.AppImage && ./Blink-*.AppImage`
- **Flatpak** (`Blink-vX.Y.Z-x86_64.flatpak`): `flatpak install --user Blink-*.flatpak` *(pulls `org.gnome.Platform//50` from Flathub)*
- **Snap** (`blink_X.Y.Z_amd64.snap`): `sudo snap install --dangerous blink_*.snap` *(unsigned local release asset)*
- **Generic tarball** (`blink-vX.Y.Z-linux-x86_64.tar.gz`): extract into `/` after installing runtime deps
- `SHA256SUMS.txt`

### Build from source

**Dependencies**

```bash
# Manjaro / Arch
sudo pacman -S --needed meson ninja pkgconf glib2 gtk3 \
  libayatana-appindicator libx11 libxss libcanberra

# Debian / Ubuntu
sudo apt install meson ninja-build pkg-config libglib2.0-dev libgtk-3-dev \
  libayatana-appindicator3-dev libx11-dev libxss-dev libcanberra-dev desktop-file-utils
```

**Manjaro / Arch (`PKGBUILD`, recommended)**

```bash
BUILDDIR=/tmp/blink-pkg PKGDEST=/tmp/blink-pkg SRCDEST=/tmp/blink-pkg makepkg -si
# Uninstall:
sudo pacman -R blink
```

**Any Linux distro (Meson)**

```bash
meson setup build-rel --buildtype=release --prefix=/usr
meson compile -C build-rel
meson test -C build-rel --print-errorlogs
sudo meson install -C build-rel
# Uninstall:
sudo ninja -C build-rel uninstall
```

---

## Testing

```bash
meson setup build
meson compile -C build
meson test -C build --print-errorlogs -v
```

| Suite | Coverage | Deps |
| --- | --- | --- |
| `blink:timer` | Transitions, idle pause/reset, fullscreen delay, suspend/lock resets, warning, timed pauses, wakeup alignment, stretch reminder | `libc` only |
| `blink:config` | Defaults, round-trip, corrupt/out-of-range fallback, XDG autostart quoting & cleanup | GLib only |
| `blink:stats` | Date parsing, break counters, active ms accumulation, midnight rollover, 7-day window, corrupt CSV handling | GLib only |

Quick live UI test (leaves `config.ini` untouched) & optional checks:
```bash
./build/blink --work-seconds 15 --break-seconds 5 --snooze-seconds 20 \
  --idle-pause-seconds 10 --idle-reset-seconds 20

meson setup build-san -Db_sanitize=address,undefined -Db_lundef=false
meson test -C build-san --print-errorlogs
desktop-file-validate data/io.github.francescaclementine.blink.desktop
```

---

## Usage

Launch **Blink** from your app menu or run `blink` (single-instance). Autostart: **Tray → Settings… → Start on login → Save**.

| Flag | Default | Purpose |
| --- | --- | --- |
| `-w`, `--work-seconds=SEC` | `1200` | Work interval |
| `-b`, `--break-seconds=SEC` | `20` | Break duration |
| `-s`, `--snooze-seconds=SEC` | `300` | Snooze duration |
| `--idle-pause-seconds=SEC` | `120` | Idle time to auto-pause |
| `--idle-reset-seconds=SEC` | `300` | Idle time to reset cycle |

During a break: `Esc` always dismisses (even in strict mode), **Skip** restarts the cycle (hidden in strict mode), **Snooze** defers the break.

- **Config** (`~/.config/blink/config.ini`): `work_seconds`, `break_seconds`, `snooze_seconds`, `idle_pause_seconds`, `idle_reset_seconds`, `sound_enabled`, `strict_mode`, `stretch_reminder_enabled`, `start_on_login`. Missing or malformed files fall back safely to defaults.
- **Stats** (`~/.local/share/blink/stats.csv`): `date,completed_breaks,skipped_breaks,snoozed_breaks,active_seconds` (**Tray → Stats…**).

---

## Layout

```text
src/
├── timer.{h,c}         # Pure C11 state machine (no GTK/GLib/X11)
├── activity.{h,c}      # XScreenSaver idle & fullscreen detection
├── config.{h,c}        # GKeyFile config & XDG autostart (no GTK)
├── stats.{h,c}         # Daily stats model & CSV storage (no GTK)
├── overlay.{h,c}       # Full-screen overlay, Cairo ring & warning toast
├── tray.{h,c}          # libayatana-appindicator3 tray menu
├── settings.{h,c}      # Lazy dark GTK3 settings window
├── stats_window.{h,c}  # Lazy dark GTK3 stats window
└── main.c              # GtkApplication, D-Bus & sound
data/                   # style.css, blink.gresource.xml, desktop entry, SVG icons
tests/                  # test_timer.c, test_config.c, test_stats.c
```

---

## Benchmarks

Release build on `Linux 6.18.68-1-MANJARO x86_64` (`eDP-1` 1920×1080, active work mode, 30 s window `t=5s` → `t=35s`):

| Metric | `t=5s` | `t=35s` |
| --- | ---: | ---: |
| `VmRSS` | 45,172 kB (44.1 MB) | 45,368 kB (44.3 MB) *(35,188 kB `Shared_Clean`)* |
| `Pss` | 12,425 kB (12.1 MB) | 12,452 kB (12.2 MB) |
| `Private_Dirty` | 9,992 kB (9.8 MB) | 9,996 kB (9.8 MB) |
| `RssAnon` | 9,904 kB (9.7 MB) | 9,908 kB (9.7 MB) |
| Threads / CPU | 8 → 5 | `0.0000 s` (`0.000%` over 30.02 s) |

> `VmRSS` exceeds 30 MB due to shared GTK3/Cairo/D-Bus libraries; private memory is **9.8 MB** (`Pss` **12.2 MB**).
> Not run on this host: 1-hour soak, dual-monitor hotplug (only `eDP-1` attached), and `valgrind` (not installed). Under ASan + LSan + UBSan, all 3 unit tests passed with zero leaks/UB and a live work → break → work → `SIGTERM` run had zero Blink `src/` leak frames (remaining reports were one-time `libfontconfig`/`libpangoft2`/`libexpat` caches).

---

## Notes & License

- `libayatana-appindicator3` 0.6.1 logs a deprecation warning recommending `libayatana-appindicator-glib`.
- Licensed under [MIT](LICENSE).
