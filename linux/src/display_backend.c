#include "display_backend.h"

#include <string.h>

#ifdef HAVE_GTK_LAYER_SHELL
#include <gtk-layer-shell/gtk-layer-shell.h>
#endif

BlinkDisplayBackend blink_display_backend_current(void) {
    GdkDisplay *display = gdk_display_get_default();
    if (display != NULL) {
        const char *type_name = G_OBJECT_TYPE_NAME(display);
        if (type_name != NULL && strstr(type_name, "Wayland") != NULL)
            return BLINK_DISPLAY_BACKEND_WAYLAND;
        if (type_name != NULL && strstr(type_name, "X11") != NULL)
            return BLINK_DISPLAY_BACKEND_X11;
    }

    const char *session_type = g_getenv("XDG_SESSION_TYPE");
    if (g_getenv("WAYLAND_DISPLAY") != NULL ||
        (session_type != NULL && strcmp(session_type, "wayland") == 0))
        return BLINK_DISPLAY_BACKEND_WAYLAND;
    if (g_getenv("DISPLAY") != NULL ||
        (session_type != NULL && strcmp(session_type, "x11") == 0))
        return BLINK_DISPLAY_BACKEND_X11;
    return BLINK_DISPLAY_BACKEND_UNKNOWN;
}

const char *blink_display_backend_name(BlinkDisplayBackend backend) {
    switch (backend) {
    case BLINK_DISPLAY_BACKEND_X11:
        return "X11";
    case BLINK_DISPLAY_BACKEND_WAYLAND:
        return "Wayland";
    case BLINK_DISPLAY_BACKEND_UNKNOWN:
    default:
        return "unknown";
    }
}

gboolean blink_wayland_layer_shell_supported(void) {
#ifdef HAVE_GTK_LAYER_SHELL
    return blink_display_backend_current() == BLINK_DISPLAY_BACKEND_WAYLAND &&
           gtk_layer_is_supported();
#else
    return FALSE;
#endif
}

#ifdef HAVE_GTK_LAYER_SHELL
static gboolean prepare_layer_window(GtkWindow *window, GdkMonitor *monitor) {
    if (window == NULL || !blink_wayland_layer_shell_supported())
        return FALSE;
    gtk_layer_init_for_window(window);
    gtk_layer_set_namespace(window, "blink");
    if (monitor != NULL)
        gtk_layer_set_monitor(window, monitor);
    return TRUE;
}
#endif

gboolean blink_wayland_prepare_overlay_window(GtkWindow *window,
                                              GdkMonitor *monitor) {
#ifdef HAVE_GTK_LAYER_SHELL
    if (!prepare_layer_window(window, monitor))
        return FALSE;
    gtk_layer_set_layer(window, GTK_LAYER_SHELL_LAYER_OVERLAY);
    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);
    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_TOP, TRUE);
    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
    gtk_layer_set_exclusive_zone(window, -1);
    gtk_layer_set_keyboard_mode(window,
                                GTK_LAYER_SHELL_KEYBOARD_MODE_ON_DEMAND);
    return TRUE;
#else
    (void)window;
    (void)monitor;
    return FALSE;
#endif
}

gboolean blink_wayland_prepare_warning_window(GtkWindow *window,
                                              GdkMonitor *monitor) {
#ifdef HAVE_GTK_LAYER_SHELL
    if (!prepare_layer_window(window, monitor))
        return FALSE;
    gtk_layer_set_layer(window, GTK_LAYER_SHELL_LAYER_OVERLAY);
    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);
    gtk_layer_set_anchor(window, GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
    gtk_layer_set_margin(window, GTK_LAYER_SHELL_EDGE_RIGHT, 24);
    gtk_layer_set_margin(window, GTK_LAYER_SHELL_EDGE_BOTTOM, 24);
    gtk_layer_set_exclusive_zone(window, 0);
    gtk_layer_set_keyboard_mode(window, GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);
    return TRUE;
#else
    (void)window;
    (void)monitor;
    return FALSE;
#endif
}
