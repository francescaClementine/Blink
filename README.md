<div align="center">
  <img src="linux/data/icons/io.github.francescaclementine.blink.svg" width="96" height="96" alt="Blink logo" />
  <h1>Blink</h1>
  <p><strong>A calm, ultra-light 20-20-20 eye break reminder for Linux (X11 / XFCE) and Android.</strong></p>
  <p>
    <a href="https://github.com/francescaClementine/Blink/actions/workflows/ci.yml"><img src="https://github.com/francescaClementine/Blink/actions/workflows/ci.yml/badge.svg" alt="CI" /></a>
    <a href="https://github.com/francescaClementine/Blink/releases/latest"><img src="https://img.shields.io/github/v/release/francescaClementine/Blink?color=4db6ac" alt="Latest release" /></a>
    <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-4db6ac" alt="MIT License" /></a>
    <img src="https://img.shields.io/badge/Linux-X11%20%2F%20XFCE-171b22" alt="Linux: X11 / XFCE" />
    <img src="https://img.shields.io/badge/Android-8.0%2B-171b22" alt="Android 8.0+" />
    <img src="https://img.shields.io/badge/private%20RAM-9.8%20MB-171b22" alt="Linux private RAM: 9.8 MB" />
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
  Native <strong>C11 &amp; GTK3</strong> on Linux and <strong>Kotlin &amp; Jetpack Compose</strong> on Android — sharing one calm dark ui and <strong>zero network access</strong>.
</p>

---

## Screenshots

<p align="center">
  <img src="linux/docs/screenshots/break-overlay.png" alt="Blink full-screen break overlay" width="100%" />
</p>

| Pre-break warning | Settings | Stats |
| :---: | :---: | :---: |
| <img src="linux/docs/screenshots/pre-break-warning.png" alt="Blink pre-break warning toast" /> | <img src="linux/docs/screenshots/settings.png" alt="Blink Settings window" width="260" /> | <img src="linux/docs/screenshots/stats.png" alt="Blink Stats window" width="290" /> |
| *10 s non-focus-stealing toast* | *Durations, sound, strict mode &amp; autostart* | *Daily &amp; 7-day breakdown* |

---

## Highlights

| | Feature | Details |
| :---: | :--- | :--- |
| 🖥️ | **Linux full-screen overlay** | Covers every connected X11 monitor above docks and panels, with fade in/out, responsive scaling, and RandR hotplug handling. Zero windows or redraw timers kept while hidden. |
| 📱 | **Android companion app** | Toggle between **Notification** mode (with full-screen intent) and **Full-screen overlay** (`SYSTEM_ALERT_WINDOW`), plus quiet ongoing countdown notification and screen-off auto-pause. |
| 🎨 | **Calm dark design** | `#0f1115` background, soft white text, single `#4db6ac` teal accent, tabular numerals (`tnum=1`), and smooth animated progress rings on both platforms. |
| ⌨️ | **Never traps your input** | Zero keyboard/pointer grabs on X11; `Esc` (Linux) and `×` / Back (Android) always dismiss — even in strict mode. |
| 🧠 | **Smart activity awareness** | Pauses/resets on idle (`XScreenSaver`), delays breaks during fullscreen apps, pauses on screen lock, and resets after suspend (`CLOCK_BOOTTIME` + `login1`) on Linux; pauses on `ACTION_SCREEN_OFF` on Android. |
| 🔒 | **Private &amp; offline** | Zero network access, no telemetry. Local `config.ini` / `SharedPreferences` and `stats.csv` on both platforms. |

---

## Install

Every tagged release on **[GitHub Releases](https://github.com/francescaClementine/Blink/releases/latest)** attaches Linux and Android builds alongside `SHA256SUMS.txt`:

| Platform / Format | Install command |
| :--- | :--- |
| **Manjaro / Arch** (`blink-X.Y.Z-1-x86_64.pkg.tar.zst`) | `sudo pacman -U blink-*-x86_64.pkg.tar.zst` |
| **AppImage** (`Blink-vX.Y.Z-x86_64.AppImage`) | `chmod +x Blink-*.AppImage && ./Blink-*.AppImage` |
| **Flatpak bundle** (`Blink-vX.Y.Z-x86_64.flatpak`) | `flatpak install --user Blink-*.flatpak` |
| **Snap** (`blink_X.Y.Z_amd64.snap`) | `sudo snap install --dangerous blink_*.snap` |
| **Generic Linux** (`blink-vX.Y.Z-linux-x86_64.tar.gz`) | Extract into `/` after installing runtime deps |
| **Android 8.0+** (`Blink-vX.Y.Z-android.apk`) | `adb install -r Blink-*-android.apk` *(or open the APK on your phone)* |

> **Notes**
> - **Flatpak** pulls `org.gnome.Platform//50` from Flathub and omits system-bus `login1` access (`CLOCK_BOOTTIME` handles suspend resets inside the sandbox). **Start on login** uses the Background portal inside Flatpak.
> - **Snap** is unsigned outside the Snap Store, so `--dangerous` is required for local installs.
> - **AppImage** supports **Start on login** automatically via `$APPIMAGE`.
> - **Android** release APKs are currently debug-signed so they install directly without a separate keystore setup.

<details>
<summary><strong>Build from source (Linux &amp; Android)</strong></summary>

<br />

**Linux dependencies**

```bash
# Manjaro / Arch
sudo pacman -S --needed meson ninja pkgconf glib2 gtk3 \
  libayatana-appindicator libx11 libxss libcanberra

# Debian / Ubuntu
sudo apt install meson ninja-build pkg-config libglib2.0-dev libgtk-3-dev \
  libayatana-appindicator3-dev libx11-dev libxss-dev libcanberra-dev desktop-file-utils appstream
```

**Linux — Manjaro / Arch (`PKGBUILD`, recommended)**

```bash
cd linux
BUILDDIR=/tmp/blink-pkg PKGDEST=/tmp/blink-pkg SRCDEST=/tmp/blink-pkg makepkg -si
# Uninstall: sudo pacman -R blink
```

**Linux — Meson (any distro)**

```bash
meson setup linux/build linux --buildtype=release --prefix=/usr
meson compile -C linux/build
meson test -C linux/build --print-errorlogs
sudo meson install -C linux/build
# Uninstall: sudo ninja -C linux/build uninstall
```

**Android (JDK 21 + Android SDK 36)**

```bash
cd android
export JAVA_HOME=/usr/lib/jvm/java-21-openjdk
export ANDROID_HOME="$HOME/Android/Sdk"
./gradlew testDebugUnitTest assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

</details>

---

## Usage

### Linux

Launch **Blink** from your application menu or run `blink` (single-instance). Enable autostart under **Tray icon → Settings… → Start on login → Save**.

- **Tray menu**: live remaining time, `Pause` / `Resume`, `Pause for 30 min`, `Pause for 1 hour`, `Break now`, `Stats…`, `Settings…`, and `Quit`.
- **During a break**: press **`Esc`** to dismiss (always works, even in strict mode), **Skip** to start a fresh cycle (hidden in strict mode), or **Snooze** to defer.

| Flag | Default | Purpose |
| :--- | :---: | :--- |
| `-w`, `--work-seconds=SEC` | `1200` | Work interval |
| `-b`, `--break-seconds=SEC` | `20` | Break duration |
| `-s`, `--snooze-seconds=SEC` | `300` | Snooze duration |
| `--idle-pause-seconds=SEC` | `120` | Idle time to auto-pause |
| `--idle-reset-seconds=SEC` | `300` | Idle time to reset cycle |

Local files: `~/.config/blink/config.ini` (`GKeyFile`) and `~/.local/share/blink/stats.csv`.

### Android

Open **Blink**, pick **Notification** or **Full-screen overlay** under **Settings**, use **Test 15s/5s** if you want a quick check, and tap **Start Blink** on the **Timer** tab. See [android/README.md](android/README.md) for details.

---

## Movement breaks

When the stretch reminder is enabled, Blink can turn the break after four eye breaks or sixty minutes of active time into a two minute movement break. The overlay shows four plain text cues for thirty seconds each. The cues cover a neck tilt, shoulder rolls, a wrist stretch, and standing to walk. The existing countdown ring and break controls remain available.

### Safety guidance

Move gently and use a small comfortable range. Stop any cue that causes pain, numbness, dizziness, or sharp discomfort. Skip movements that do not suit your body and sit again if you feel unsteady. This guidance is general information and is not medical advice.

## Benchmarks (Linux)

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
> **Verification scope:** A 1-hour soak, dual-monitor hotplug (only `eDP-1` was attached), `valgrind` (not installed), live desktop runs of the CI-built `.AppImage` / `.flatpak` / `.snap` packages, and a physical Android phone launch were not run on this host.

---

## Development

<details>
<summary><strong>Repository layout</strong></summary>

<br />

```text
blink/
├── linux/                 # Everything Linux (C11 / GTK3 / Meson / packaging / screenshots)
│   ├── src/               # timer, activity, config, stats, overlay, tray, settings, stats_window, main
│   ├── data/              # style.css, GResource, desktop entry, metainfo XML, SVG icons
│   ├── docs/screenshots/  # Desktop UI screenshots
│   ├── tests/             # test_timer.c, test_config.c, test_stats.c
│   ├── flatpak/           # Flatpak manifest & Flathub shared-modules submodule
│   ├── snap/              # Snapcraft recipe (core24 + gnome extension)
│   ├── meson.build
│   ├── PKGBUILD
│   ├── LICENSE
│   └── README.md
├── android/               # Everything Android (Kotlin / Jetpack Compose / Gradle)
│   ├── app/src/main/      # core (timer/config/stats), service (FGS/overlay), UI
│   ├── app/src/test/      # BlinkTimerTest & BlinkStatsTest
│   ├── LICENSE
│   └── README.md
└── .github/workflows/     # Unified ci.yml & 6-format release.yml
```

</details>

<details>
<summary><strong>Testing &amp; validation</strong></summary>

<br />

```bash
# Linux unit tests & metadata checks
meson setup linux/build linux
meson compile -C linux/build
meson test -C linux/build --print-errorlogs -v
desktop-file-validate linux/data/io.github.francescaclementine.blink.desktop
appstreamcli validate --pedantic linux/data/io.github.francescaclementine.blink.metainfo.xml

# Linux quick live UI test (leaves config.ini untouched)
./linux/build/blink --work-seconds 15 --break-seconds 5 --snooze-seconds 20 \
  --idle-pause-seconds 10 --idle-reset-seconds 20

# Android unit tests
(cd android && JAVA_HOME=/usr/lib/jvm/java-21-openjdk ANDROID_HOME="$HOME/Android/Sdk" ./gradlew testDebugUnitTest)
```

</details>

> **Known notes:** `libayatana-appindicator3` 0.6.1 logs a deprecation warning recommending `libayatana-appindicator-glib`. Linux builds are X11-only for now (Wayland is not yet supported).

---

<div align="center">
  <p>Licensed under the <a href="LICENSE">MIT License</a> · Built for Linux &amp; Android</p>
</div>
