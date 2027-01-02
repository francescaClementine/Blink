# Contributing to Blink

Thank you for your interest in contributing to **Blink**! Whether this is your first open-source pull request or your hundredth, you are welcome here.

Blink started as a 20-20-20 eye break reminder, and our goal is to grow it into a calm, free, **offline desk-health companion** for Linux and Android (covering eye rest, breathing, hydration, posture/stretches, and wider Linux desktop support including Wayland).

---

## Where to Start

1. Browse the [open issues](https://github.com/francescaClementine/Blink/issues).
2. Look for labels that fit your experience:
   - `good first issue` — great for first-time contributors
   - `linux` — C11, GTK3, GLib, Cairo, Meson
   - `android` — Kotlin, Jetpack Compose, Gradle
   - `documentation` / `testing` — docs, device testing, screenshots
3. **Claim the issue** by commenting `/assign` (or leave a short plan if you want feedback first). Our workflow automatically assigns **1 active issue per contributor at a time** — once your PR is merged, you can claim another!
4. Please mention whether you're participating through **WOCS** or **SWoC** so we apply the right labels and merge timing.

---

## Winter of Code Social (WOCS) 2026

Blink is part of **Winter of Code Social (WOCS) 2026**!

- Register on the WOCS portal: https://woc.codesocial.tech
- Leaderboard: https://woc.codesocial.tech/leaderboard
- Please keep discussions public in the GitHub issues/PRs or our project forum inside the Code Social Discord (`#find-a-project`).

### Labels & Points (for WOCS Maintainers / Contributors)

Every eligible PR must have the exact lowercase labels added **before** it is merged:

| Label | Meaning | Points |
| :--- | :--- | :---: |
| `wocs` | Marks the PR as part of WOCS | — |
| `level 1` | Small or beginner-friendly fix/doc/test | 2 |
| `level 2` | Moderate feature or refactor | 5 |
| `level 3` | Large or complex feature (e.g., Wayland, new health module) | 11 |

> Labels are case- and space-sensitive (`wocs`, `level 1`, `level 2`, `level 3`). Once a PR is merged, its assigned level is final.

---

## Social Winter of Code (SWoC) 2027

Blink is also participating in **Social Winter of Code (SWoC) 2027** (`https://swoc.in`) as a **General / Open Source** project.

Every eligible SWoC PR must have the exact labels added **before** it is merged:

| Label | Meaning | Points |
| :--- | :--- | :---: |
| `SWoC27` | Marks the PR as part of SWoC 2027 | — |
| `Easy` | Small or beginner-friendly fix/doc/test | +20 |
| `Medium` | Moderate feature or refactor | +30 |
| `Hard` | Large or complex feature | +40 |

> **WOCS vs. SWoC:** These are two separate programs — please mention which one you are participating in so we apply the right labels (`wocs` + `level X` **or** `SWoC27` + `Easy`/`Medium`/`Hard`) before merging.

---

## Local Setup & Testing

### Linux (`linux/`)

**Dependencies**

```bash
# Manjaro / Arch
sudo pacman -S --needed meson ninja pkgconf glib2 gtk3 json-glib gtk-layer-shell \
  wayland wayland-protocols libayatana-appindicator libx11 libxss libcanberra

# Debian / Ubuntu
sudo apt install meson ninja-build pkg-config libglib2.0-dev libgtk-3-dev \
  libjson-glib-dev libgtk-layer-shell-dev libwayland-dev wayland-protocols \
  libayatana-appindicator3-dev libx11-dev libxss-dev libcanberra-dev \
  desktop-file-utils appstream
```

**Build & run unit tests**

```bash
meson setup linux/build linux
meson compile -C linux/build
meson test -C linux/build --print-errorlogs -v
```

**Quick live test (short intervals, doesn't modify your config)**

```bash
./linux/build/blink --work-seconds 15 --break-seconds 5 --snooze-seconds 20 \
  --idle-pause-seconds 10 --idle-reset-seconds 20
```

See [linux/WAYLAND.md](linux/WAYLAND.md) for notes on Wayland prototyping.

### Android (`android/`)

Requires **JDK 21** and **Android SDK 36**.

```bash
cd android
export JAVA_HOME=/usr/lib/jvm/java-21-openjdk
export ANDROID_HOME="$HOME/Android/Sdk"
./gradlew testDebugUnitTest assembleDebug
```

To install on a connected phone/emulator:

```bash
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

---

## Pull Request Process

1. **Fork** the repository and clone your fork.
2. **Create a branch** from `main`:
   ```bash
   git checkout -b feat/short-description
   ```
3. Make focused changes that match the scope of the issue.
4. **Run the build and unit tests** for every platform you touched (`linux/` and/or `android/`).
5. Push to your fork and **open a pull request** against `main`:
   - Link the issue (`Closes #<number>`).
   - Briefly describe what changed and how you tested it.
   - Include screenshots or a short screen recording for UI changes.
6. Respond to review feedback on the PR. Keep everything on GitHub or the Discord project forum.

---

## Project Rules & Conventions

- **Stay offline & private:** No network requests, analytics, tracking, or required accounts.
- **Never trap the user:** On Linux, never grab the keyboard/pointer; `Esc` must always dismiss breaks even in strict mode. On Android, `×` / Back must always dismiss.
- **Keep it lightweight:** Avoid heavy new dependencies. Pure timer/logic modules should stay decoupled from UI so they remain unit-testable.
- **Match existing style:**
  - **Linux:** C11, GTK3/GLib conventions, clean warning-free builds, CSS in `linux/data/style.css`.
  - **Android:** Kotlin, Jetpack Compose, keep unit tests in `android/app/src/test/`.
- **Keep commits clean:** Use short, descriptive commit messages (e.g., `feat: ...`, `fix: ...`, `docs: ...`).

---

## AI Usage Policy

AI-assisted contributions are **allowed with disclosure**, as long as:

1. You **understand and review** every line you submit and can explain it during PR review.
2. You **build, test, and verify** the changes yourself before opening a PR.
3. You briefly mention in the PR description if AI tools helped generate part of the code.

Blindly pasted, untested, or unreviewed AI-generated PRs will be closed.

---

## Need Help?

- Ask on the relevant GitHub issue or PR.
- For WOCS participants, use our project forum in the Code Social Discord `#find-a-project` channel (or `#wocs-help` for program questions).
