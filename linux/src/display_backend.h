#pragma once

#include <gtk/gtk.h>

typedef enum {
    BLINK_DISPLAY_BACKEND_UNKNOWN = 0,
    BLINK_DISPLAY_BACKEND_X11,
    BLINK_DISPLAY_BACKEND_WAYLAND
} BlinkDisplayBackend;

BlinkDisplayBackend blink_display_backend_current(void);
const char *blink_display_backend_name(BlinkDisplayBackend backend);

/* Returns TRUE when this build contains the optional layer shell support
 * and the running compositor advertises the protocol. */
gboolean blink_wayland_layer_shell_supported(void);

/* Prepare a break overlay as a layer shell surface anchored to every edge
 * of monitor. Call before the window is realized. Returns FALSE when the
 * caller should use the existing window placement path. */
gboolean blink_wayland_prepare_overlay_window(GtkWindow *window,
                                              GdkMonitor *monitor);

/* Prepare the warning toast as a layer shell surface anchored to the
 * bottom right corner of monitor. Call before the window is realized. */
gboolean blink_wayland_prepare_warning_window(GtkWindow *window,
                                              GdkMonitor *monitor);
