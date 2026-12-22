# Blink for Android

Lightweight, offline 20-20-20 eye break reminder built with **Kotlin**, **Jetpack Compose**, and a dark `#0f1115` / `#4db6ac` theme matching the desktop Blink app.

## Features

- **Both break modes** (switch in **Settings**):
  - **Notification** — high-priority break alert with full-screen intent, `Snooze`, and `Skip` actions.
  - **Full-screen overlay** (`SYSTEM_ALERT_WINDOW`) — true full-screen dark overlay with animated progress ring, `Look far away and blink.`, and dismiss button (`×` / Back always works, even in strict mode).
- **Screen-off awareness** — pauses while the screen is off and resets the cycle after a configurable away threshold.
- **Ongoing countdown notification** — shows remaining time with `Pause`, `Break now`, and `Stop` controls.
- **Local config & stats** — durations, quick `Test 15s/5s` preset, break chime, strict mode, 60-min stretch reminder, start on boot, and Today / 7-day stats stored locally as `stats.csv`. Zero network access.

## Build & Install

```bash
export JAVA_HOME=/usr/lib/jvm/java-21-openjdk
export ANDROID_HOME="$HOME/Android/Sdk"

./gradlew testDebugUnitTest assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

Or copy `app/build/outputs/apk/debug/app-debug.apk` to your phone and open it to install.

## License

MIT — see [LICENSE](LICENSE).
