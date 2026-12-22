<div align="center">
  <img src="data/icons/io.github.francescaclementine.blink.svg" width="96" height="96" alt="Blink logo" />
  <h1>Blink</h1>
  <p><strong>A calm, ultra-light 20-20-20 eye break reminder for Linux (X11 / XFCE).</strong></p>
  <p>
    <a href="https://github.com/francescaClementine/Blink/actions/workflows/ci.yml"><img src="https://github.com/francescaClementine/Blink/actions/workflows/ci.yml/badge.svg" alt="CI" /></a>
    <a href="https://github.com/francescaClementine/Blink/releases/latest"><img src="https://img.shields.io/github/v/release/francescaClementine/Blink?color=4db6ac" alt="Latest release" /></a>
    <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-4db6ac" alt="MIT License" /></a>
    <img src="https://img.shields.io/badge/platform-X11%20%2F%20XFCE-171b22" alt="Platform: X11 / XFCE" />
    <img src="https://img.shields.io/badge/private%20RAM-9.8%20MB-171b22" alt="Private RAM: 9.8 MB" />
  </p>
  <p>
    <a href="#screenshots">Screenshots</a> ·
    <a href="#highlights">Highlights</a> ·
    <a href="#install">Install</a> ·
    <a href="#usage">Usage</a> ·
    <a href="#benchmarks">Benchmarks</a> ·
    <a href="#development">Development</a>
  </p>
</div>

<br />

<p align="center">
  Every 20 minutes, look at something 20 feet (6 m) away for 20 seconds.<br />
  Written in native <strong>C11 &amp; GTK3</strong> with a hand-crafted dark UI, smooth Cairo progress ring, and <strong>zero network access</strong>.
</p>

---

## Screenshots

<p align="center">
  <img src="docs/screenshots/break-overlay.png" alt="Blink full-screen break overlay" width="100%" />
</p>

| Pre-break warning | Settings | Stats |
| :---: | :---: | :---: |
| <img src="docs/screenshots/pre-break-warning.png" alt="Blink pre-break warning toast" /> | <img src="docs/screenshots/settings.png" alt="Blink Settings window" width="260" /> | <img src="docs/screenshots/stats.png" alt="Blink Stats window" width="290" /> |
| *10 s non-focus-stealing toast* | *Durations, sound, strict mode &amp; autostart* | *Daily &amp; 7-day breakdown* |

---

## Highlights

| | Feature | Details |
| :---: | :--- | :--- |
| 🖥️ | **True full-screen overlay** | Covers every connected monitor above docks and panels, with fade in/out, responsive scaling, and RandR hotplug handling. Zero windows or redraw timers kept while hidden. |
| 🎨 | **Calm dark design** | `#0f1115` background, soft white text, single `#4db6ac` teal accent, bundled via GResource. Tabular numerals (`tnum=1`) keep the countdown rock-steady inside an animated Cairo ring. |
| ⌨️ | **Never traps your input** | Zero keyboard/pointer grabs and no `override-redirect`. `Esc` (and window close) always dismisses — even in strict mode. |
| 🧠 | **Smart activity awareness** | Pauses after 2 min idle and resets after 5 min idle (`XScreenSaver`), delays breaks during fullscreen apps (`_NET_WM_STATE_FULLSCREEN`), pauses on screen lock, and resets after suspend (`CLOCK_BOOTTIME` + `login1`). |
| 🔒 | **Private &amp; offline** | No internet, no telemetry, no background browser engine. Config (`config.ini`) and stats (`stats.csv`) stay strictly local; missing or broken files fall back cleanly to defaults. |
| ⚡ | **Tiny footprint** | **9.8 MB** private RAM (`Pss` **12.2 MB**) and **0.000%** steady-state idle CPU. |

---

## Install

Grab the latest release from **[GitHub Releases](https://github.com/francescaClementine/Blink/releases/latest)** (`v0.1.2` sizes shown below, verified with `SHA256SUMS.txt`):

| Format | Size | Install command |
| :--- | ---: | :--- |
| **Manjaro / Arch** (`.pkg.tar.zst`) | 43 KB | `sudo pacman -U blink-0.1.2-1-x86_64.pkg.tar.zst` |
| **AppImage** (`.AppImage`) | 29.3 MB | `chmod +x Blink-v0.1.2-x86_64.AppImage && ./Blink-v0.1.2-x86_64.AppImage` |
| **Flatpak bundle** (`.flatpak`) | 272 KB | `flatpak install --user Blink-v0.1.2-x86_64.flatpak` |
| **Snap** (`.snap`) | 17.3 MB | `sudo snap install --dangerous blink_0.1.2_amd64.snap` |
| **Generic Linux** (`.tar.gz`) | 50 KB | Extract into `/` after installing runtime deps |

> **Notes**
> - The **Flatpak** bundle pulls `org.gnome.Platform//50` from Flathub and omits system-bus `login1` access (`CLOCK_BOOTTIME` handles suspend resets inside the sandbox).
> - The **Snap** asset is unsigned outside the Snap Store, so `--dangerous` is required for local installs.
> - **AppImage** supports **Start on login** automatically by storing `$APPIMAGE` instead of the temporary mount path.

<details>
<summary><strong>Build from source (Manjaro / Arch &amp; Debian / Ubuntu)</strong></summary>

<br />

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
# Uninstall: sudo pacman -R blink
```

**Any Linux distro (Meson)**

```bash
meson setup build-rel --buildtype=release --prefix=/usr
meson compile -C build-rel
meson test -C build-rel --print-errorlogs
sudo meson install -C build-rel
# Uninstall: sudo ninja -C build-rel uninstall
```

</details>

---

## Usage

Launch **Blink** from your application menu or run `blink` (single-instance). Enable autostart under **Tray icon → Settings… → Start on login → Save**.

- **Tray menu**: live remaining time, `Pause` / `Resume`, `Pause for 30 min`, `Pause for 1 hour`, `Break now`, `Stats…`, `Settings…`, and `Quit`.
- **During a break**: press **`Esc`** to dismiss (always works, even in strict mode), **Skip** to start a fresh cycle (hidden in strict mode), or **Snooze** to defer.
- **Optional reminders**: soft break chime (`libcanberra`) and a 60-minute active-time stretch notification (`org.freedesktop.Notifications`).

### CLI Flags

| Flag | Default | Purpose |
| :--- | :---: | :--- |
| `-w`, `--work-seconds=SEC` | `1200` | Work interval |
| `-b`, `--break-seconds=SEC` | `20` | Break duration |
| `-s`, `--snooze-seconds=SEC` | `300` | Snooze duration |
| `--idle-pause-seconds=SEC` | `120` | Idle time to auto-pause |
| `--idle-reset-seconds=SEC` | `300` | Idle time to reset cycle |

### Local Files

| Path | Format &amp; contents |
| :--- | :--- |
| `~/.config/blink/config.ini` | `GKeyFile` settings (`work_seconds`, `break_seconds`, `snooze_seconds`, `idle_pause_seconds`, `idle_reset_seconds`, `sound_enabled`, `strict_mode`, `stretch_reminder_enabled`, `start_on_login`). Missing/corrupt entries fall back safely to defaults. |
| `~/.local/share/blink/stats.csv` | `date,completed_breaks,skipped_breaks,snoozed_breaks,active_seconds` with automatic midnight rollover. Both **Settings…** and **Stats…** windows are created on demand and destroyed when closed. |

---

## Benchmarks

Release build on `Linux 6.18.68-1-MANJARO x86_64` (single `eDP-1` 1920×1080 display, active work mode, 30 s steady-state window `t=5s` → `t=35s`):

| Metric | `t=5s` | `t=35s` |
| :--- | ---: | ---: |
| `VmRSS` | 45,172 kB (44.1 MB) | 45,368 kB (44.3 MB) *(35,188 kB `Shared_Clean`)* |
| `Pss` | 12,425 kB (12.1 MB) | 12,452 kB (12.2 MB) |
| `Private_Dirty` | 9,992 kB (9.8 MB) | 9,996 kB (9.8 MB) |
| `RssAnon` | 9,904 kB (9.7 MB) | 9,908 kB (9.7 MB) |
| Threads / CPU | 8 → 5 | `0.0000 s` (`0.000%` over 30.02 s) |

> Total `VmRSS` exceeds 30 MB because shared GTK3, Cairo, Pango, and D-Bus libraries map ~35 MB of `Shared_Clean` pages; Blink's private footprint is **9.8 MB** (`Pss` **12.2 MB**).
>
> **Verification scope:** A 1-hour soak, dual-monitor hotplug (only `eDP-1` was attached), `valgrind` (not installed), and live desktop launches of the CI-built `.AppImage` / `.flatpak` / `.snap` packages were not run on this host. Under ASan + LSan + UBSan, all 3 unit tests passed with zero leaks/UB and a live work → break → work → `SIGTERM` run showed zero Blink `src/` leak frames (remaining reports came from one-time `libfontconfig` / `libpangoft2` / `libexpat` caches).

---

## Development

<details>
<summary><strong>Testing &amp; validation</strong></summary>

<br />

```bash
meson setup build
meson compile -C build
meson test -C build --print-errorlogs -v
```

| Suite | Coverage | Toolkit deps |
| :--- | :--- | :--- |
| `blink:timer` | Transitions, idle pause/reset, fullscreen delay, suspend/lock resets, warning, timed pauses, wakeup alignment, stretch reminder | `libc` only |
| `blink:config` | Defaults, round-trip, corrupt/out-of-range fallback, XDG autostart quoting &amp; `$APPIMAGE` handling | GLib only |
| `blink:stats` | Date parsing, break counters, active ms accumulation, midnight rollover, 7-day window, corrupt CSV handling | GLib only |

Quick live UI test (leaves `config.ini` untouched) &amp; metadata checks:

```bash
./build/blink --work-seconds 15 --break-seconds 5 --snooze-seconds 20 \
  --idle-pause-seconds 10 --idle-reset-seconds 20

meson setup build-san -Db_sanitize=address,undefined -Db_lundef=false
meson test -C build-san --print-errorlogs
desktop-file-validate data/io.github.francescaclementine.blink.desktop
appstreamcli validate --pedantic data/io.github.francescaclementine.blink.metainfo.xml
```

</details>

<details>
<summary><strong>Project layout</strong></summary>

<br />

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
data/                   # style.css, blink.gresource.xml, desktop, metainfo, SVG icons
flatpak/                # Flatpak manifest & Flathub shared-modules submodule
snap/                   # Snapcraft recipe (core24 + gnome extension)
tests/                  # test_timer.c, test_config.c, test_stats.c
.github/workflows/      # ci.yml & multi-format release.yml
```

</details>

> **Known notes:** `libayatana-appindicator3` 0.6.1 logs a deprecation warning recommending `libayatana-appindicator-glib`. X11-only for now (Wayland is not yet supported).

---

<div align="center">
  <p>Licensed under the <a href="LICENSE">MIT License</a> · Built with C11, GTK3 &amp; Cairo</p>
</div>
