# Wayland support

Blink now detects whether GTK opened an X11 or Wayland display. The X11 path is unchanged. On Wayland, Blink uses the optional gtk-layer-shell library when it was available at build time and the compositor advertises the wlr-layer-shell protocol.

## Why layer shell

Wayland clients cannot position ordinary windows, keep them above other windows, or cover every monitor by setting global coordinates. The layer shell protocol is designed for panels, notifications, and overlays. Blink anchors one break surface to all four edges of each monitor in the overlay layer. The warning toast is anchored to the bottom right corner of the primary monitor with a 24 pixel margin.

The break surface requests keyboard input on demand rather than exclusive keyboard access. Escape, the action buttons, and the existing timers therefore remain the ways out of a break, and the compositor stays in control of focus.

## Compositor behavior

| Session | Expected behavior |
| --- | --- |
| Sway and other wlroots compositors | Layer shell overlay on each monitor |
| KDE Plasma | Layer shell overlay on each monitor |
| Hyprland | Layer shell overlay on each monitor |
| GNOME | No layer shell protocol, so Blink logs a warning and uses regular fullscreen GTK windows |
| X11 and XWayland | Existing X11 placement path |

Tray visibility still depends on the desktop providing a StatusNotifier host. Some Wayland desktops need an extension or a bar with tray support.

## Known limits

Idle time and fullscreen detection use XScreenSaver and X11 window properties. Those values would only describe XWayland clients in a Wayland session, so Blink does not open that display on Wayland. Breaks still run on the normal timer, but idle resets and fullscreen suppression are unavailable until a portable idle protocol path is added.

Monitor hotplug rebuilds use the existing GTK monitor signals. Fractional scaling is handled by GTK and the compositor because the layer surface is anchored to the output instead of sized from global coordinates.

## Building

The Wayland dependency is optional and controlled by a Meson feature option:

```sh
meson setup build -Dwayland=enabled
meson compile -C build
meson test -C build
```

Use `-Dwayland=disabled` for an X11 only build. The default `auto` value enables layer shell support when gtk-layer-shell is installed and otherwise keeps the fallback path.

At startup Blink logs the detected backend and whether layer shell is available. That log line is the first thing to include in a Wayland bug report, together with the compositor name and version.

## Manual test checklist

1. Start Blink in a Sway, KDE Plasma, or Hyprland session and confirm the startup log says layer shell is available.
2. Trigger a break with one monitor and with multiple monitors. Every output should be covered.
3. Dismiss with Escape and with each action button.
4. Confirm the warning toast appears at the bottom right of the primary monitor and does not take keyboard focus.
5. Repeat in GNOME and confirm the warning is logged and a regular fullscreen window still appears.
6. Repeat in an X11 session and confirm placement, idle detection, and fullscreen suppression behave as before.
