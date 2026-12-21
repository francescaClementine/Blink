<div align="center">
  <img src="data/icons/io.github.francescaclementine.blink.svg" width="88" height="88" alt="Blink icon" />
  <h1>Blink</h1>
  <p><strong>Lightweight 20-20-20 eye break reminder for Manjaro XFCE (X11).</strong></p>
  <p>C11 · GTK3 · GLib · Cairo · Meson · <code>libayatana-appindicator</code> · <code>libXScrnSaver</code> · <code>libcanberra</code></p>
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

### Full-screen break overlay
![Blink full-screen break overlay](docs/screenshots/break-overlay.png)

### Pre-break warning toast
![Blink pre-break warning toast](docs/screenshots/pre-break-warning.png)

### Settings and Stats
| Settings | Stats |
| --- | --- |
| ![Blink Settings window](docs/screenshots/settings.png) | ![Blink Stats window](docs/screenshots/stats.png) |

---

## Features

- **20-20-20 cycle** — `CLOCK_MONOTONIC` timer with a `CLOCK_BOOTTIME` suspend-gap guard.
- **Full-screen multi-monitor overlay** — dark theme (`#0f1115`, soft white text, `#4db6ac` teal accent) bundled via GResource; dynamic rule text, tabular-numeral countdown, frame-clock Cairo progress ring, fade in/out, responsive scaling, and RandR hotplug handling. Zero overlay windows or redraw timers kept while hidden.
- **Never traps input** — no keyboard/pointer grabs and no `override-redirect`. `Esc` (and window close) always dismisses, even in strict mode.
- **Activity aware** — pauses after 2 min idle and resets after 5 min idle (XScreenSaver); ignores idle and delays breaks for fullscreen windows (`_NET_WM_STATE_FULLSCREEN`); resets after suspend (`org.freedesktop.login1` + `CLOCK_BOOTTIME`); pauses on screen lock.
- **Warnings & tray** — bottom-right 10 s pre-break toast, optional 60 min stretch reminder (`org.freedesktop.Notifications`), and tray menu (`Pause`/`Resume`, `30 min`, `1 hour`, `Break now`, `Stats…`, `Settings…`, `Quit`).
- **Safe config & local stats** — `~/.config/blink/config.ini` (`GKeyFile`, falls back safely on missing/broken files), optional sound, strict mode, autostart on login, and `~/.local/share/blink/stats.csv` with lazy `Today` / `7 days` windows.
- **Offline & lean** — no network access, ~9.8 MB private RAM (`Pss` ~12.2 MB), `0.000%` steady-state idle CPU.

---

## Dependencies

**Manjaro / Arch**
```bash
sudo pacman -S --needed meson ninja pkgconf glib2 gtk3 \
  libayatana-appindicator libx11 libxss libcanberra
```

**Debian / Ubuntu**
```bash
sudo apt install meson ninja-build pkg-config libglib2.0-dev libgtk-3-dev \
  libayatana-appindicator3-dev libx11-dev libxss-dev libcanberra-dev desktop-file-utils
```

---

## Install

### Manjaro / Arch (`PKGBUILD`, recommended)

```bash
BUILDDIR=/tmp/blink-pkg PKGDEST=/tmp/blink-pkg SRCDEST=/tmp/blink-pkg makepkg -si
# Uninstall:
sudo pacman -R blink
```

*(Builds from the local checkout via `$startdir`; omit the `/tmp/blink-pkg` vars to build in place.)*

### Any Linux distro (Meson)

```bash
meson setup build-rel --buildtype=release --prefix=/usr
meson compile -C build-rel
meson test -C build-rel --print-errorlogs
sudo meson install -C build-rel
# Uninstall:
sudo ninja -C build-rel uninstall
```

Installs `/usr/bin/blink`, `io.github.francescaclementine.blink.desktop`, `io.github.francescaclementine.blink.svg`, and `blink-tray-symbolic.svg`.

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

Quick live UI test (does not modify `config.ini`):
```bash
./build/blink --work-seconds 15 --break-seconds 5 --snooze-seconds 20 \
  --idle-pause-seconds 10 --idle-reset-seconds 20
```

Sanitizers (ASan + LSan + UBSan) and desktop entry check:
```bash
meson setup build-san -Db_sanitize=address,undefined -Db_lundef=false
meson compile -C build-san
meson test -C build-san --print-errorlogs
desktop-file-validate data/io.github.francescaclementine.blink.desktop
```

---

## Usage

Launch **Blink** from your app menu or run `blink` (single-instance). Enable autostart via **Tray → Settings… → Start on login → Save**.

| Flag | Default | Purpose |
| --- | --- | --- |
| `-w`, `--work-seconds=SEC` | `1200` | Work interval |
| `-b`, `--break-seconds=SEC` | `20` | Break duration |
| `-s`, `--snooze-seconds=SEC` | `300` | Snooze duration |
| `--idle-pause-seconds=SEC` | `120` | Idle time to auto-pause |
| `--idle-reset-seconds=SEC` | `300` | Idle time to reset cycle |

During a break: `Esc` always dismisses (even in strict mode), **Skip** starts a fresh cycle (hidden in strict mode), **Snooze** defers the break.

### Configuration (`~/.config/blink/config.ini`)

```ini
[blink]
work_seconds=1200
break_seconds=20
snooze_seconds=300
idle_pause_seconds=120
idle_reset_seconds=300
sound_enabled=false
strict_mode=false
stretch_reminder_enabled=false
start_on_login=false
```

Missing or malformed files fall back to defaults without crashing; invalid keys fall back individually. Autostart writes `~/.config/autostart/io.github.francescaclementine.blink.desktop`.

### Statistics (`~/.local/share/blink/stats.csv`)

Columns: `date,completed_breaks,skipped_breaks,snoozed_breaks,active_seconds`. Open **Tray → Stats…** for **Today** and **7 days**.

---

## Module Layout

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

Release build on `Linux 6.18.68-1-MANJARO x86_64` (single `eDP-1` 1920×1080, active work mode, 30 s steady-state window `t=5s` → `t=35s`):

| Metric | `t=5s` | `t=35s` |
| --- | ---: | ---: |
| `VmRSS` | 45,172 kB (44.1 MB) | 45,368 kB (44.3 MB) *(35,188 kB `Shared_Clean`)* |
| `Pss` | 12,425 kB (12.1 MB) | 12,452 kB (12.2 MB) |
| `Private_Dirty` | 9,992 kB (9.8 MB) | 9,996 kB (9.8 MB) |
| `RssAnon` | 9,904 kB (9.7 MB) | 9,908 kB (9.7 MB) |
| Threads | 8 | 5 |
| CPU delta | — | `0.0000 s` (`0.000%` over 30.02 s) |

> `VmRSS` exceeds 30 MB due to shared GTK3/Cairo/D-Bus libraries; private memory is **9.8 MB** (`Pss` **12.2 MB**).
> Not run on this host: 1-hour soak, dual-monitor hotplug (only `eDP-1` attached), and `valgrind` (not installed). Under ASan + LSan + UBSan, all 3 unit tests passed with zero leaks/UB and a live work → break → work → `SIGTERM` run had zero Blink `src/` leak frames (remaining reports were one-time `libfontconfig`/`libpangoft2`/`libexpat` caches).

---

## Notes & License

- `libayatana-appindicator3` 0.6.1 logs a deprecation warning recommending `libayatana-appindicator-glib`.
- Licensed under [MIT](LICENSE).
