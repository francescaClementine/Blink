#include "activity.h"
#include "display_backend.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/extensions/scrnsaver.h>
#include <stdlib.h>
#include <unistd.h>

struct BlinkActivity {
    Display *display;
    XScreenSaverInfo *ss_info;
    Atom atom_active_window;
    Atom atom_wm_state;
    Atom atom_wm_state_fullscreen;
    Atom atom_wm_pid;
    bool has_xss;
};

static bool g_x11_error = false;

static int ignore_x_error(Display *display, XErrorEvent *event) {
    (void)display;
    (void)event;
    g_x11_error = true;
    return 0;
}

BlinkActivity *blink_activity_new(void) {
    BlinkActivity *activity = calloc(1, sizeof(*activity));
    if (activity == NULL) {
        return NULL;
    }

    /* XWayland would only report X11 clients, so idle and fullscreen
     * detection stay unavailable on Wayland instead of guessing. */
    if (blink_display_backend_current() == BLINK_DISPLAY_BACKEND_WAYLAND)
        return activity;
    activity->display = XOpenDisplay(NULL);
    if (activity->display == NULL) {
        return activity;
    }

    int event_base = 0;
    int error_base = 0;
    if (XScreenSaverQueryExtension(activity->display, &event_base,
                                   &error_base)) {
        activity->ss_info = XScreenSaverAllocInfo();
        activity->has_xss = (activity->ss_info != NULL);
    }

    activity->atom_active_window =
        XInternAtom(activity->display, "_NET_ACTIVE_WINDOW", False);
    activity->atom_wm_state =
        XInternAtom(activity->display, "_NET_WM_STATE", False);
    activity->atom_wm_state_fullscreen =
        XInternAtom(activity->display, "_NET_WM_STATE_FULLSCREEN", False);
    activity->atom_wm_pid =
        XInternAtom(activity->display, "_NET_WM_PID", False);

    return activity;
}

bool blink_activity_get_idle_ms(BlinkActivity *activity, int64_t *out_idle_ms) {
    if (activity == NULL || out_idle_ms == NULL ||
        activity->display == NULL || !activity->has_xss ||
        activity->ss_info == NULL) {
        return false;
    }

    Window root = DefaultRootWindow(activity->display);
    if (!XScreenSaverQueryInfo(activity->display, root, activity->ss_info)) {
        return false;
    }

    *out_idle_ms = (int64_t)activity->ss_info->idle;
    return true;
}

static Window get_active_window(BlinkActivity *activity) {
    if (activity->atom_active_window == None) {
        return None;
    }

    Atom actual_type = None;
    int actual_format = 0;
    unsigned long nitems = 0;
    unsigned long bytes_after = 0;
    unsigned char *data = NULL;

    Window root = DefaultRootWindow(activity->display);
    int rc = XGetWindowProperty(activity->display, root,
                                activity->atom_active_window, 0, 1, False,
                                XA_WINDOW, &actual_type, &actual_format,
                                &nitems, &bytes_after, &data);

    Window win = None;
    if (rc == Success && actual_type == XA_WINDOW && actual_format == 32 &&
        nitems >= 1 && data != NULL) {
        win = *(const Window *)data;
    }
    if (data != NULL) {
        XFree(data);
    }
    return win;
}

static bool is_own_window(BlinkActivity *activity, Window win) {
    if (activity->atom_wm_pid == None) {
        return false;
    }

    Atom actual_type = None;
    int actual_format = 0;
    unsigned long nitems = 0;
    unsigned long bytes_after = 0;
    unsigned char *data = NULL;

    g_x11_error = false;
    int rc = XGetWindowProperty(activity->display, win, activity->atom_wm_pid,
                                0, 1, False, XA_CARDINAL, &actual_type,
                                &actual_format, &nitems, &bytes_after, &data);

    bool own = false;
    if (!g_x11_error && rc == Success && actual_type == XA_CARDINAL &&
        actual_format == 32 && nitems >= 1 && data != NULL) {
        unsigned long pid = *(const unsigned long *)data;
        own = (pid == (unsigned long)getpid());
    }
    if (data != NULL) {
        XFree(data);
    }
    return own;
}

bool blink_activity_is_fullscreen(BlinkActivity *activity) {
    if (activity == NULL || activity->display == NULL ||
        activity->atom_wm_state == None ||
        activity->atom_wm_state_fullscreen == None) {
        return false;
    }

    Window root = DefaultRootWindow(activity->display);
    Window active = get_active_window(activity);
    if (active == None || active == root) {
        return false;
    }

    bool fullscreen = false;
    unsigned long offset = 0;
    XErrorHandler prev_handler = XSetErrorHandler(ignore_x_error);

    if (is_own_window(activity, active)) {
        XSetErrorHandler(prev_handler);
        return false;
    }

    for (;;) {
        Atom actual_type = None;
        int actual_format = 0;
        unsigned long nitems = 0;
        unsigned long bytes_after = 0;
        unsigned char *data = NULL;

        g_x11_error = false;
        int rc = XGetWindowProperty(activity->display, active,
                                    activity->atom_wm_state, (long)offset, 64,
                                    False, XA_ATOM, &actual_type,
                                    &actual_format, &nitems, &bytes_after,
                                    &data);
        if (g_x11_error || rc != Success || actual_type != XA_ATOM ||
            actual_format != 32 || data == NULL) {
            if (data != NULL) {
                XFree(data);
            }
            break;
        }

        const Atom *atoms = (const Atom *)data;
        for (unsigned long i = 0; i < nitems; i++) {
            if (atoms[i] == activity->atom_wm_state_fullscreen) {
                fullscreen = true;
                break;
            }
        }
        XFree(data);

        if (fullscreen || bytes_after == 0 || nitems == 0) {
            break;
        }
        offset += nitems;
    }

    XSetErrorHandler(prev_handler);
    return fullscreen;
}

void blink_activity_free(BlinkActivity *activity) {
    if (activity == NULL) {
        return;
    }

    if (activity->ss_info != NULL) {
        XFree(activity->ss_info);
        activity->ss_info = NULL;
    }
    if (activity->display != NULL) {
        XCloseDisplay(activity->display);
        activity->display = NULL;
    }
    free(activity);
}
