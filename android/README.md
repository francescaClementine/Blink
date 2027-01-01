# Blink for Android

Lightweight, offline 20-20-20 eye break reminder built with **Kotlin**, **Jetpack Compose**, and a dark `#0f1115` / `#4db6ac` theme matching the desktop Blink app.

## Features

- **Both break modes** (switch in **Settings**):
  - **Notification** — high-priority break alert with full-screen intent, `Snooze`, and `Skip` actions.
  - **Full-screen overlay** (`SYSTEM_ALERT_WINDOW`) — true full-screen dark overlay with animated progress ring, `Look far away and blink.`, and dismiss button (`×` / Back always works, even in strict mode).
- **Screen-off awareness** — pauses while the screen is off and resets the cycle after a configurable away threshold.
- **Ongoing countdown notification** — shows remaining time with `Pause`, `Break now`, and `Stop` controls.
- **Optional Focus sessions** — start Pomodoro (25/5), Deep work (50/10), or a custom focus duration from the Timer screen. Pause/resume or stop early; when focus completes, Blink shows a restorative break and returns to the regular cycle.
- **First-run setup** — skippable and shown once: what to look after, a starting rhythm, permissions, and an optional desk check. Reopen it from **Settings → Open setup guide**.
- **Local config & stats** — durations, quick `Test 15s/5s` preset, break chime, strict mode, 60-min stretch reminder, start on boot, and Today / 7-day / 30-day stats stored locally as `stats.csv`. Zero network access.

## Build & Install

```bash
export JAVA_HOME=/usr/lib/jvm/java-21-openjdk
export ANDROID_HOME="$HOME/Android/Sdk"

./gradlew testDebugUnitTest assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

Or copy `app/build/outputs/apk/debug/app-debug.apk` to your phone and open it to install.

## F-Droid

Blink is being prepared for F-Droid. It has not been submitted or accepted yet.

### Audit checklist

- [x] **Dependencies:** only AndroidX (including Jetpack Compose) and Kotlin libraries, plus JUnit for tests. No Google Play Services or Firebase, and no prebuilt libraries except the standard Gradle wrapper.
- [x] **Trackers:** no ads, analytics or crash reporting, and no `INTERNET` permission.
- [x] **Assets:** the icons are part of this MIT-licensed repository. There are no bundled fonts or sounds.
- [x] **Permissions:** all six are used.

| Permission | Why Blink needs it |
| :--- | :--- |
| `FOREGROUND_SERVICE` | Keeps the break timer running in the background |
| `FOREGROUND_SERVICE_SPECIAL_USE` | Android 14+ needs it for this type of timer service |
| `POST_NOTIFICATIONS` | Shows the countdown, breaks and reminders on Android 13+ |
| `SYSTEM_ALERT_WINDOW` | Draws the full-screen break over other apps |
| `RECEIVE_BOOT_COMPLETED` | Starts the timer after a restart, if the user turns this on |
| `USE_FULL_SCREEN_INTENT` | Opens the break screen from a notification |

### Release build

Requires JDK 21, Android SDK 36 and build tools 36.0.0. Run in `android/`:

```bash
./gradlew assembleRelease
```

The APK is unsigned: `app/build/outputs/apk/release/app-release-unsigned.apk`. F-Droid builds from source and signs its own APK.

### Bump the version

1. In `app/build.gradle.kts`, raise `versionCode` by 1 and set `versionName`. Keep both as plain values, because F-Droid reads them as text.
2. Add `fastlane/metadata/android/en-US/changelogs/<versionCode>.txt` at the repository root (500 characters at most).
3. Commit, then run the check from the repository root **before** you push the tag:

   ```bash
   git fetch --tags
   android/scripts/check-release.sh vX.Y.Z
   ```

4. Push the tag `vX.Y.Z`. It must be `v` plus `versionName`.

> **Warning:** a `v*` tag with a wrong version or a missing changelog stops the whole release, including the Linux downloads. Running the check in step 3 finds this early.

### Submit to F-Droid

Do this after the first release that includes these changes. v0.3.0 does not.

1. Fork [fdroiddata](https://gitlab.com/fdroid/fdroiddata) on GitLab and install [fdroidserver](https://gitlab.com/fdroid/fdroidserver).
2. Clone your fork, create a branch and copy the draft recipe:

   ```bash
   git clone https://gitlab.com/YOUR_USERNAME/fdroiddata.git
   cd fdroiddata
   git checkout -b io.github.francescaclementine.blink
   cp /path/to/Blink/android/fdroid/io.github.francescaclementine.blink.yml metadata/
   ```

3. In the copy, replace every `REPLACE_` value and remove the comments. `git rev-parse 'vX.Y.Z^{commit}'` in the Blink repository prints the full commit hash.
4. Check and build it:

   ```bash
   fdroid readmeta
   fdroid rewritemeta io.github.francescaclementine.blink
   fdroid checkupdates --allow-dirty io.github.francescaclementine.blink
   fdroid lint io.github.francescaclementine.blink
   fdroid build -v -l io.github.francescaclementine.blink
   ```

5. Commit, push the branch to your fork and open a merge request to `fdroid/fdroiddata`.

### Switching from the GitHub APK

The GitHub APK is debug-signed and F-Droid uses a different key, so Android cannot update one to the other. Uninstall the GitHub APK before installing from F-Droid. **Uninstalling also deletes your local stats and settings.**

## License

MIT — see [LICENSE](LICENSE).
