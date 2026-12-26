#include "display_backend.h"

#include <glib.h>
#include <string.h>

int main(void) {
    g_assert_cmpstr(blink_display_backend_name(BLINK_DISPLAY_BACKEND_X11),
                    ==, "X11");
    g_assert_cmpstr(blink_display_backend_name(BLINK_DISPLAY_BACKEND_WAYLAND),
                    ==, "Wayland");
    g_assert_cmpstr(blink_display_backend_name(BLINK_DISPLAY_BACKEND_UNKNOWN),
                    ==, "unknown");

    if (gdk_display_get_default() == NULL) {
        g_setenv("WAYLAND_DISPLAY", "wayland-test", TRUE);
        g_assert_cmpint(blink_display_backend_current(), ==,
                        BLINK_DISPLAY_BACKEND_WAYLAND);
        g_unsetenv("WAYLAND_DISPLAY");
        g_setenv("XDG_SESSION_TYPE", "x11", TRUE);
        g_assert_cmpint(blink_display_backend_current(), ==,
                        BLINK_DISPLAY_BACKEND_X11);
    }

    g_assert_false(blink_wayland_prepare_overlay_window(NULL, NULL));
    g_assert_false(blink_wayland_prepare_warning_window(NULL, NULL));
    return 0;
}
