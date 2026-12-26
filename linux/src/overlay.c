#include "overlay.h"
#include "display_backend.h"

#include "timer.h"

#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define BLINK_STYLE_RESOURCE "/io/github/francescaclementine/blink/style.css"
#define BLINK_FADE_IN_MS 220
#define BLINK_FADE_OUT_MS 180
#define BLINK_FADE_FRAME_MS 16

typedef struct {
    BlinkOverlay *overlay;
    GtkWidget *window;
    GtkWidget *rule_label;
    GtkWidget *countdown_label;
    GtkWidget *cue_label;
    GtkWidget *ring_area;
    GtkWidget *snooze_btn;
    GtkWidget *skip_btn;
    double ring_progress;
    int64_t displayed_seconds;
    guint tick_cb_id;
    GdkScreen *screen;
    GdkRectangle geom;
    int monitor_index;
    bool is_primary;
    bool placement_applied;
    bool layer_shell;
} OverlayWindow;

struct BlinkOverlay {
    GtkCssProvider *css_provider;
    GdkScreen *css_screen;
    GdkDisplay *display;
    gulong monitor_added_id;
    gulong monitor_removed_id;
    gulong screen_monitors_changed_id;
    guint rebuild_source_id;
    GPtrArray *windows;
    BlinkOverlayCallbacks callbacks;
    int64_t work_seconds;
    int64_t break_seconds;
    int64_t snooze_seconds;
    int64_t deadline_ms;
    int64_t total_ms;
    int64_t last_remaining_seconds;
    double last_progress;
    double opacity;
    double fade_start_opacity;
    double fade_target_opacity;
    int64_t fade_start_ms;
    int64_t fade_duration_ms;
    guint fade_source_id;
    bool fading_out;
    bool strict_mode;
    bool visible;
    char cue_text[128];
    GtkWidget *warning_window;
    GtkWidget *warning_label;
    bool warning_layer_shell;
};

static double clamp_progress(double progress) {
    if (progress < 0.0) {
        return 0.0;
    }
    if (progress > 1.0) {
        return 1.0;
    }
    return progress;
}

static void format_countdown(int64_t seconds, char *buf, size_t buf_size) {
    if (seconds < 0) {
        seconds = 0;
    }
    if (seconds < 60) {
        snprintf(buf, buf_size, "%lld", (long long)seconds);
    } else {
        blink_timer_format_remaining(seconds, buf, buf_size);
    }
}

static void format_duration_words(int64_t seconds,
                                  char *buf,
                                  size_t buf_size) {
    if (seconds <= 0) {
        seconds = 1;
    }
    if (seconds % 60 == 0) {
        int64_t mins = seconds / 60;
        snprintf(buf, buf_size, "%lld %s", (long long)mins,
                 mins == 1 ? "minute" : "minutes");
    } else if (seconds < 60) {
        snprintf(buf, buf_size, "%lld %s", (long long)seconds,
                 seconds == 1 ? "second" : "seconds");
    } else {
        snprintf(buf, buf_size, "%lld min %lld s", (long long)(seconds / 60),
                 (long long)(seconds % 60));
    }
}

static void format_rule_text(const BlinkOverlay *overlay,
                             char *buf,
                             size_t buf_size) {
    char work_buf[32];
    char break_buf[32];
    format_duration_words(overlay->work_seconds, work_buf, sizeof(work_buf));
    format_duration_words(overlay->break_seconds, break_buf, sizeof(break_buf));
    snprintf(buf, buf_size,
             "20-20-20: Every %s, look at something 20 feet (6 m) away for "
             "%s.",
             work_buf, break_buf);
}

static void format_snooze_label(int64_t seconds, char *buf, size_t buf_size) {
    if (seconds <= 0) {
        seconds = BLINK_DEFAULT_SNOOZE_SECONDS;
    }
    if (seconds % 60 == 0) {
        snprintf(buf, buf_size, "Snooze %lld min", (long long)(seconds / 60));
    } else if (seconds < 60) {
        snprintf(buf, buf_size, "Snooze %lld s", (long long)seconds);
    } else {
        snprintf(buf, buf_size, "Snooze %lldm %llds", (long long)(seconds / 60),
                 (long long)(seconds % 60));
    }
}

static void request_skip(BlinkOverlay *overlay) {
    if (overlay == NULL || !overlay->visible) {
        return;
    }
    if (overlay->callbacks.on_skip != NULL) {
        overlay->callbacks.on_skip(overlay->callbacks.user_data);
    }
}

static void request_snooze(BlinkOverlay *overlay) {
    if (overlay == NULL || !overlay->visible) {
        return;
    }
    if (overlay->callbacks.on_snooze != NULL) {
        overlay->callbacks.on_snooze(overlay->callbacks.user_data);
    }
}

static void on_skip_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    request_skip(user_data);
}

static void on_snooze_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    request_snooze(user_data);
}

static gboolean on_key_press(GtkWidget *widget,
                             GdkEventKey *event,
                             gpointer user_data) {
    (void)widget;
    /* Only handle Escape here; never grab or swallow other shortcuts. */
    if (event != NULL && event->keyval == GDK_KEY_Escape) {
        request_skip(user_data);
        return TRUE;
    }
    return FALSE;
}

static gboolean on_delete_event(GtkWidget *widget,
                                GdkEvent *event,
                                gpointer user_data) {
    (void)widget;
    (void)event;
    request_skip(user_data);
    return TRUE;
}

static void ensure_css(BlinkOverlay *overlay, GdkScreen *screen) {
    if (overlay->css_provider != NULL || screen == NULL) {
        return;
    }

    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_resource(provider, BLINK_STYLE_RESOURCE);
    gtk_style_context_add_provider_for_screen(
        screen, GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    overlay->css_provider = provider;
    overlay->css_screen = screen;
}

static gboolean on_ring_draw(GtkWidget *widget, cairo_t *cr, gpointer user_data) {
    OverlayWindow *ow = user_data;
    int width = gtk_widget_get_allocated_width(widget);
    int height = gtk_widget_get_allocated_height(widget);
    double size = (double)(width < height ? width : height);
    if (size < 16.0) {
        return FALSE;
    }

    double cx = (double)width / 2.0;
    double cy = (double)height / 2.0;
    double stroke = size * 0.042;
    if (stroke < 6.0) {
        stroke = 6.0;
    } else if (stroke > 16.0) {
        stroke = 16.0;
    }
    double radius = (size / 2.0) - stroke - 4.0;
    if (radius <= 0.0) {
        return FALSE;
    }

    double progress = clamp_progress(ow->ring_progress);

    cairo_set_antialias(cr, CAIRO_ANTIALIAS_BEST);

    /* Subtle inner disc to anchor the countdown numeral */
    cairo_arc(cr, cx, cy, radius - stroke * 0.85, 0.0, 2.0 * G_PI);
    cairo_set_source_rgba(cr, 23.0 / 255.0, 27.0 / 255.0, 34.0 / 255.0, 0.45);
    cairo_fill(cr);

    /* Delicate outer halo */
    cairo_set_line_width(cr, stroke * 1.9);
    cairo_arc(cr, cx, cy, radius, 0.0, 2.0 * G_PI);
    cairo_set_source_rgba(cr, 77.0 / 255.0, 182.0 / 255.0, 172.0 / 255.0, 0.06);
    cairo_stroke(cr);

    /* Background track */
    cairo_set_line_width(cr, stroke);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_arc(cr, cx, cy, radius, 0.0, 2.0 * G_PI);
    cairo_set_source_rgba(cr, 154.0 / 255.0, 165.0 / 255.0, 180.0 / 255.0, 0.16);
    cairo_stroke(cr);

    /* Calm teal remaining-time arc sweeping from 12 o'clock */
    if (progress > 0.001) {
        double start_angle = -G_PI / 2.0;
        double end_angle = start_angle + (2.0 * G_PI * progress);
        cairo_set_line_width(cr, stroke);
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        cairo_arc(cr, cx, cy, radius, start_angle, end_angle);
        cairo_set_source_rgba(cr, 77.0 / 255.0, 182.0 / 255.0, 172.0 / 255.0,
                              0.96);
        cairo_stroke(cr);
    }

    return FALSE;
}

static void apply_state_to_window(OverlayWindow *ow,
                                  int64_t remaining_seconds,
                                  double progress) {
    if (ow->displayed_seconds != remaining_seconds) {
        char countdown_buf[32];
        format_countdown(remaining_seconds, countdown_buf,
                         sizeof(countdown_buf));
        gtk_label_set_text(GTK_LABEL(ow->countdown_label), countdown_buf);
        ow->displayed_seconds = remaining_seconds;
    }

    double clamped = clamp_progress(progress);
    bool changed = fabs(clamped - ow->ring_progress) > 0.0005;
    ow->ring_progress = clamped;
    if (changed && ow->tick_cb_id == 0 && ow->ring_area != NULL &&
        gtk_widget_get_mapped(ow->ring_area)) {
        gtk_widget_queue_draw(ow->ring_area);
    }
}

static gboolean on_ring_tick(GtkWidget *widget,
                             GdkFrameClock *frame_clock,
                             gpointer user_data) {
    (void)frame_clock;
    OverlayWindow *ow = user_data;
    BlinkOverlay *overlay = ow->overlay;
    if (overlay == NULL || !overlay->visible || overlay->fading_out ||
        overlay->total_ms <= 0 || overlay->deadline_ms <= 0) {
        ow->tick_cb_id = 0;
        return G_SOURCE_REMOVE;
    }

    int64_t now_ms = blink_timer_monotonic_ms();
    int64_t rem_ms = overlay->deadline_ms - now_ms;
    if (rem_ms < 0) {
        rem_ms = 0;
    }

    double progress = clamp_progress((double)rem_ms / (double)overlay->total_ms);
    int64_t rem_s = rem_ms > 0 ? (rem_ms + 999) / 1000 : 0;

    if (rem_s != ow->displayed_seconds) {
        char countdown_buf[32];
        format_countdown(rem_s, countdown_buf, sizeof(countdown_buf));
        gtk_label_set_text(GTK_LABEL(ow->countdown_label), countdown_buf);
        ow->displayed_seconds = rem_s;
    }

    if (fabs(progress - ow->ring_progress) > 0.0005) {
        ow->ring_progress = progress;
        if (gtk_widget_get_mapped(widget)) {
            gtk_widget_queue_draw(widget);
        }
    }

    if (rem_ms == 0) {
        ow->tick_cb_id = 0;
        return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}

static gboolean on_overlay_map_event(GtkWidget *widget,
                                     GdkEvent *event,
                                     gpointer user_data) {
    (void)event;
    OverlayWindow *ow = user_data;
    if (ow != NULL && ow->layer_shell) {
        if (ow->is_primary) {
            gtk_window_present_with_time(GTK_WINDOW(widget),
                                         GDK_CURRENT_TIME);
        }
        return FALSE;
    }
    if (ow == NULL || ow->placement_applied) {
        return FALSE;
    }
    ow->placement_applied = true;

    GdkWindow *gdk_win = gtk_widget_get_window(widget);
    if (gdk_win != NULL) {
        gdk_window_set_fullscreen_mode(gdk_win,
                                       GDK_FULLSCREEN_ON_CURRENT_MONITOR);
    }
    if (ow->geom.width > 0 && ow->geom.height > 0) {
        gtk_window_move(GTK_WINDOW(widget), ow->geom.x, ow->geom.y);
        gtk_window_resize(GTK_WINDOW(widget), ow->geom.width, ow->geom.height);
    }
    if (ow->screen != NULL && ow->monitor_index >= 0) {
        gtk_window_fullscreen_on_monitor(GTK_WINDOW(widget), ow->screen,
                                         ow->monitor_index);
    } else {
        gtk_window_fullscreen(GTK_WINDOW(widget));
    }

    gtk_window_set_keep_above(GTK_WINDOW(widget), TRUE);
    gtk_window_stick(GTK_WINDOW(widget));
    if (ow->is_primary) {
        gtk_window_present_with_time(GTK_WINDOW(widget), GDK_CURRENT_TIME);
    }
    return FALSE;
}

static int clamp_int(int val, int min_val, int max_val) {
    if (val < min_val) {
        return min_val;
    }
    if (val > max_val) {
        return max_val;
    }
    return val;
}

static void apply_font_size(GtkWidget *label, int px, bool tabular_nums) {
    PangoAttrList *attrs = pango_attr_list_new();
    pango_attr_list_insert(attrs, pango_attr_size_new_absolute(px * PANGO_SCALE));
    if (tabular_nums) {
        pango_attr_list_insert(attrs, pango_attr_font_features_new("tnum=1"));
    }
    gtk_label_set_attributes(GTK_LABEL(label), attrs);
    pango_attr_list_unref(attrs);
}

static OverlayWindow *create_overlay_window(BlinkOverlay *overlay,
                                              GdkScreen *screen,
                                              int monitor_index,
                                              const GdkRectangle *geom,
                                              bool is_primary) {
    OverlayWindow *ow = calloc(1, sizeof(*ow));
    if (ow == NULL) {
        return NULL;
    }

    ow->overlay = overlay;
    ow->displayed_seconds = -1;
    ow->screen = screen;
    ow->monitor_index = monitor_index;
    ow->is_primary = is_primary;
    if (geom != NULL) {
        ow->geom = *geom;
    }

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    GdkMonitor *monitor = NULL;
    if (monitor_index >= 0 && overlay->display != NULL) {
        monitor = gdk_display_get_monitor(overlay->display, monitor_index);
    }
    ow->layer_shell =
        blink_wayland_prepare_overlay_window(GTK_WINDOW(win), monitor);
    gtk_window_set_title(GTK_WINDOW(win), "Blink");
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(win), TRUE);
    gtk_window_stick(GTK_WINDOW(win));
    gtk_window_set_accept_focus(GTK_WINDOW(win), TRUE);
    gtk_window_set_focus_on_map(GTK_WINDOW(win), is_primary ? TRUE : FALSE);
    /* NORMAL hint lets Xfwm4 grant true edge-to-edge _NET_WM_STATE_FULLSCREEN
     * covering panels and docks rather than framing the window as a dialog. */
    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_NORMAL);

    gtk_style_context_add_class(gtk_widget_get_style_context(win),
                                "blink-overlay");

    int ref_w = (geom != NULL && geom->width > 0) ? geom->width : 1920;
    int ref_h = (geom != NULL && geom->height > 0) ? geom->height : 1080;
    int min_dim = ref_w < ref_h ? ref_w : ref_h;

    int ring_size = clamp_int((int)(min_dim * 0.28), 180, 420);
    int countdown_px = clamp_int((int)(ring_size * 0.30), 52, 128);
    int rule_px = clamp_int((int)(min_dim * 0.026), 18, 40);
    int cue_px = clamp_int((int)(min_dim * 0.019), 15, 28);
    int margin_top = clamp_int((int)(ref_h * 0.08), 28, 120);
    int margin_bottom = clamp_int((int)(ref_h * 0.06), 24, 96);
    int margin_x = clamp_int((int)(ref_w * 0.06), 24, 120);
    int max_rule_chars = clamp_int(ref_w / 32, 34, 62);
    int cue_gap = clamp_int((int)(min_dim * 0.022), 12, 32);

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_top(root, margin_top);
    gtk_widget_set_margin_bottom(root, margin_bottom);
    gtk_widget_set_margin_start(root, margin_x);
    gtk_widget_set_margin_end(root, margin_x);

    /* Top: 20-20-20 rule */
    char rule_text[160];
    format_rule_text(overlay, rule_text, sizeof(rule_text));
    GtkWidget *rule = gtk_label_new(rule_text);
    gtk_label_set_justify(GTK_LABEL(rule), GTK_JUSTIFY_CENTER);
    gtk_label_set_line_wrap(GTK_LABEL(rule), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(rule), max_rule_chars);
    gtk_widget_set_halign(rule, GTK_ALIGN_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(rule),
                                "blink-rule");
    apply_font_size(rule, rule_px, false);

    /* Centre: countdown & progress ring */
    GtkWidget *center = gtk_box_new(GTK_ORIENTATION_VERTICAL, cue_gap);
    gtk_widget_set_halign(center, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(center, GTK_ALIGN_CENTER);
    gtk_widget_set_vexpand(center, TRUE);

    GtkWidget *ring_overlay = gtk_overlay_new();
    gtk_widget_set_halign(ring_overlay, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(ring_overlay, GTK_ALIGN_CENTER);

    GtkWidget *ring_area = gtk_drawing_area_new();
    gtk_widget_set_size_request(ring_area, ring_size, ring_size);
    gtk_container_add(GTK_CONTAINER(ring_overlay), ring_area);

    GtkWidget *countdown = gtk_label_new("");
    gtk_widget_set_halign(countdown, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(countdown, GTK_ALIGN_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(countdown),
                                "blink-countdown");
    apply_font_size(countdown, countdown_px, true);
    gtk_overlay_add_overlay(GTK_OVERLAY(ring_overlay), countdown);

    GtkWidget *cue = gtk_label_new(overlay->cue_text);
    gtk_label_set_justify(GTK_LABEL(cue), GTK_JUSTIFY_CENTER);
    gtk_label_set_line_wrap(GTK_LABEL(cue), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(cue), "blink-cue");
    apply_font_size(cue, cue_px, false);

    gtk_box_pack_start(GTK_BOX(center), ring_overlay, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(center), cue, FALSE, FALSE, 0);

    /* Bottom: actions & Esc hint */
    GtkWidget *bottom = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_halign(bottom, GTK_ALIGN_CENTER);

    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_set_halign(actions, GTK_ALIGN_CENTER);

    char snooze_label[48];
    format_snooze_label(overlay->snooze_seconds, snooze_label,
                        sizeof(snooze_label));

    GtkWidget *snooze_btn = gtk_button_new_with_label(snooze_label);
    gtk_style_context_add_class(gtk_widget_get_style_context(snooze_btn),
                                "blink-action");

    GtkWidget *skip_btn = gtk_button_new_with_label("Skip");
    gtk_style_context_add_class(gtk_widget_get_style_context(skip_btn),
                                "blink-action");
    gtk_widget_set_can_default(skip_btn, FALSE);
    gtk_widget_set_no_show_all(skip_btn, TRUE);
    gtk_widget_set_visible(skip_btn, !overlay->strict_mode);

    gtk_box_pack_start(GTK_BOX(actions), skip_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(actions), snooze_btn, FALSE, FALSE, 0);

    GtkWidget *hint = gtk_label_new("Press Esc to dismiss");
    gtk_style_context_add_class(gtk_widget_get_style_context(hint),
                                "blink-hint");

    gtk_box_pack_start(GTK_BOX(bottom), actions, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bottom), hint, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(root), rule, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), center, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(root), bottom, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(win), root);

    g_signal_connect(ring_area, "draw", G_CALLBACK(on_ring_draw), ow);
    g_signal_connect(skip_btn, "clicked", G_CALLBACK(on_skip_clicked), overlay);
    g_signal_connect(snooze_btn, "clicked", G_CALLBACK(on_snooze_clicked),
                     overlay);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key_press), overlay);
    g_signal_connect(win, "delete-event", G_CALLBACK(on_delete_event), overlay);
    g_signal_connect(win, "map-event", G_CALLBACK(on_overlay_map_event), ow);

    ow->window = win;
    ow->rule_label = rule;
    ow->countdown_label = countdown;
    ow->cue_label = cue;
    ow->ring_area = ring_area;
    ow->snooze_btn = snooze_btn;
    ow->skip_btn = skip_btn;
    gtk_widget_set_opacity(win, overlay->opacity);
    apply_state_to_window(ow, overlay->last_remaining_seconds,
                          overlay->last_progress);
    if (overlay->deadline_ms > 0 && overlay->total_ms > 0) {
        ow->tick_cb_id = gtk_widget_add_tick_callback(ring_area, on_ring_tick,
                                                      ow, NULL);
    }
    return ow;
}

static void stop_ring_ticks(BlinkOverlay *overlay) {
    if (overlay->windows == NULL) {
        return;
    }

    for (guint i = 0; i < overlay->windows->len; i++) {
        OverlayWindow *ow = g_ptr_array_index(overlay->windows, i);
        if (ow != NULL && ow->tick_cb_id != 0 && ow->ring_area != NULL) {
            gtk_widget_remove_tick_callback(ow->ring_area, ow->tick_cb_id);
            ow->tick_cb_id = 0;
        }
    }
}

static void apply_opacity(BlinkOverlay *overlay, double opacity) {
    if (opacity < 0.0) {
        opacity = 0.0;
    } else if (opacity > 1.0) {
        opacity = 1.0;
    }
    overlay->opacity = opacity;

    if (overlay->windows == NULL) {
        return;
    }
    for (guint i = 0; i < overlay->windows->len; i++) {
        OverlayWindow *ow = g_ptr_array_index(overlay->windows, i);
        if (ow != NULL && ow->window != NULL) {
            gtk_widget_set_opacity(ow->window, opacity);
        }
    }
}

static void cancel_fade(BlinkOverlay *overlay) {
    if (overlay->fade_source_id != 0) {
        g_source_remove(overlay->fade_source_id);
        overlay->fade_source_id = 0;
    }
}

static void destroy_windows(BlinkOverlay *overlay) {
    if (overlay->windows == NULL) {
        return;
    }

    stop_ring_ticks(overlay);
    for (guint i = 0; i < overlay->windows->len; i++) {
        OverlayWindow *ow = g_ptr_array_index(overlay->windows, i);
        if (ow != NULL) {
            if (ow->window != NULL) {
                gtk_widget_destroy(ow->window);
            }
            free(ow);
        }
    }
    g_ptr_array_set_size(overlay->windows, 0);
}

static gboolean on_fade_step(gpointer user_data) {
    BlinkOverlay *overlay = user_data;
    int64_t elapsed = blink_timer_monotonic_ms() - overlay->fade_start_ms;
    double t = overlay->fade_duration_ms > 0
                   ? (double)elapsed / (double)overlay->fade_duration_ms
                   : 1.0;
    if (t < 0.0) {
        t = 0.0;
    } else if (t > 1.0) {
        t = 1.0;
    }

    double inv = 1.0 - t;
    double eased = 1.0 - (inv * inv * inv);
    double current =
        overlay->fade_start_opacity +
        (overlay->fade_target_opacity - overlay->fade_start_opacity) * eased;
    apply_opacity(overlay, current);

    if (t >= 1.0) {
        overlay->fade_source_id = 0;
        if (overlay->fading_out) {
            overlay->fading_out = false;
            destroy_windows(overlay);
        }
        return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}

static void start_fade(BlinkOverlay *overlay,
                       double target_opacity,
                       int64_t duration_ms,
                       bool fading_out) {
    cancel_fade(overlay);
    overlay->fade_start_opacity = overlay->opacity;
    overlay->fade_target_opacity = target_opacity;
    overlay->fade_start_ms = blink_timer_monotonic_ms();
    overlay->fade_duration_ms = duration_ms;
    overlay->fading_out = fading_out;
    overlay->fade_source_id =
        g_timeout_add(BLINK_FADE_FRAME_MS, on_fade_step, overlay);
}

static void build_windows(BlinkOverlay *overlay) {
    destroy_windows(overlay);

    GdkScreen *screen = gdk_screen_get_default();
    GdkDisplay *display = overlay->display != NULL
                              ? overlay->display
                              : gdk_display_get_default();
    ensure_css(overlay, screen);

    if (display == NULL || screen == NULL ||
        gdk_display_get_n_monitors(display) <= 0) {
        OverlayWindow *ow = create_overlay_window(overlay, screen, -1, NULL,
                                                  true);
        if (ow != NULL) {
            if (!ow->layer_shell) {
                gtk_window_fullscreen(GTK_WINDOW(ow->window));
            }
            gtk_widget_show_all(ow->window);
            g_ptr_array_add(overlay->windows, ow);
        }
        return;
    }

    int n_monitors = gdk_display_get_n_monitors(display);
    int created = 0;
    for (int i = 0; i < n_monitors; i++) {
        GdkMonitor *monitor = gdk_display_get_monitor(display, i);
        if (monitor == NULL) {
            continue;
        }

        GdkRectangle geom;
        gdk_monitor_get_geometry(monitor, &geom);
        if (geom.width <= 0 || geom.height <= 0) {
            continue;
        }

        bool is_primary = gdk_monitor_is_primary(monitor) || (n_monitors == 1);
        OverlayWindow *ow =
            create_overlay_window(overlay, screen, i, &geom, is_primary);
        if (ow == NULL) {
            continue;
        }

        if (!ow->layer_shell) {
            gtk_window_move(GTK_WINDOW(ow->window), geom.x, geom.y);
        gtk_window_set_default_size(GTK_WINDOW(ow->window), geom.width,
                                    geom.height);
        gtk_window_resize(GTK_WINDOW(ow->window), geom.width, geom.height);
            gtk_window_fullscreen_on_monitor(GTK_WINDOW(ow->window), screen, i);
        }
        gtk_widget_show_all(ow->window);
        g_ptr_array_add(overlay->windows, ow);
        created++;
    }

    if (created == 0) {
        OverlayWindow *ow =
            create_overlay_window(overlay, screen, -1, NULL, true);
        if (ow != NULL) {
            if (!ow->layer_shell) {
                gtk_window_fullscreen(GTK_WINDOW(ow->window));
            }
            gtk_widget_show_all(ow->window);
            g_ptr_array_add(overlay->windows, ow);
        }
    }
}

static void cancel_rebuild(BlinkOverlay *overlay) {
    if (overlay->rebuild_source_id != 0) {
        g_source_remove(overlay->rebuild_source_id);
        overlay->rebuild_source_id = 0;
    }
}

static gboolean on_rebuild_timeout(gpointer user_data) {
    BlinkOverlay *overlay = user_data;
    overlay->rebuild_source_id = 0;
    if (overlay->visible) {
        build_windows(overlay);
    }
    return G_SOURCE_REMOVE;
}

static void schedule_rebuild(BlinkOverlay *overlay) {
    if (!overlay->visible || overlay->fading_out) {
        return;
    }
    /* Coalesce bursts of RandR add/remove/layout signals while docking. */
    cancel_rebuild(overlay);
    overlay->rebuild_source_id =
        g_timeout_add(150, on_rebuild_timeout, overlay);
}

static void on_monitors_changed(GdkDisplay *display,
                                GdkMonitor *monitor,
                                gpointer user_data) {
    (void)display;
    (void)monitor;
    schedule_rebuild(user_data);
}

static void on_screen_monitors_changed(GdkScreen *screen, gpointer user_data) {
    (void)screen;
    schedule_rebuild(user_data);
}

BlinkOverlay *blink_overlay_new(const BlinkOverlayCallbacks *callbacks,
                                int64_t snooze_seconds) {
    BlinkOverlay *overlay = calloc(1, sizeof(*overlay));
    if (overlay == NULL) {
        return NULL;
    }

    if (callbacks != NULL) {
        overlay->callbacks = *callbacks;
    }
    overlay->work_seconds = BLINK_DEFAULT_WORK_SECONDS;
    overlay->break_seconds = BLINK_DEFAULT_BREAK_SECONDS;
    overlay->snooze_seconds =
        snooze_seconds > 0 ? snooze_seconds : BLINK_DEFAULT_SNOOZE_SECONDS;
    overlay->last_remaining_seconds = 0;
    overlay->last_progress = 1.0;
    snprintf(overlay->cue_text, sizeof(overlay->cue_text), "%s",
             blink_timer_break_prompt(false, 0));

    overlay->windows = g_ptr_array_new();
    overlay->display = gdk_display_get_default();
    if (overlay->display != NULL) {
        overlay->monitor_added_id =
            g_signal_connect(overlay->display, "monitor-added",
                             G_CALLBACK(on_monitors_changed), overlay);
        overlay->monitor_removed_id =
            g_signal_connect(overlay->display, "monitor-removed",
                             G_CALLBACK(on_monitors_changed), overlay);
    }

    ensure_css(overlay, gdk_screen_get_default());
    if (overlay->css_screen != NULL) {
        overlay->screen_monitors_changed_id =
            g_signal_connect(overlay->css_screen, "monitors-changed",
                             G_CALLBACK(on_screen_monitors_changed), overlay);
    }
    return overlay;
}

void blink_overlay_set_snooze_seconds(BlinkOverlay *overlay,
                                      int64_t snooze_seconds) {
    if (overlay == NULL) {
        return;
    }

    overlay->snooze_seconds =
        snooze_seconds > 0 ? snooze_seconds : BLINK_DEFAULT_SNOOZE_SECONDS;

    if (overlay->windows == NULL) {
        return;
    }

    char snooze_label[48];
    format_snooze_label(overlay->snooze_seconds, snooze_label,
                        sizeof(snooze_label));
    for (guint i = 0; i < overlay->windows->len; i++) {
        OverlayWindow *ow = g_ptr_array_index(overlay->windows, i);
        if (ow != NULL && ow->snooze_btn != NULL) {
            gtk_button_set_label(GTK_BUTTON(ow->snooze_btn), snooze_label);
        }
    }
}

void blink_overlay_set_durations(BlinkOverlay *overlay,
                                 int64_t work_seconds,
                                 int64_t break_seconds) {
    if (overlay == NULL) {
        return;
    }

    overlay->work_seconds =
        work_seconds > 0 ? work_seconds : BLINK_DEFAULT_WORK_SECONDS;
    overlay->break_seconds =
        break_seconds > 0 ? break_seconds : BLINK_DEFAULT_BREAK_SECONDS;

    if (overlay->windows == NULL) {
        return;
    }

    char rule_text[160];
    format_rule_text(overlay, rule_text, sizeof(rule_text));
    for (guint i = 0; i < overlay->windows->len; i++) {
        OverlayWindow *ow = g_ptr_array_index(overlay->windows, i);
        if (ow != NULL && ow->rule_label != NULL) {
            gtk_label_set_text(GTK_LABEL(ow->rule_label), rule_text);
        }
    }
}

void blink_overlay_set_strict_mode(BlinkOverlay *overlay, bool strict_mode) {
    if (overlay == NULL) {
        return;
    }

    overlay->strict_mode = strict_mode;
    if (overlay->windows == NULL) {
        return;
    }

    for (guint i = 0; i < overlay->windows->len; i++) {
        OverlayWindow *ow = g_ptr_array_index(overlay->windows, i);
        if (ow != NULL && ow->skip_btn != NULL) {
            gtk_widget_set_visible(ow->skip_btn, !strict_mode);
        }
    }
}

void blink_overlay_set_cue_text(BlinkOverlay *overlay, const char *cue_text) {
    if (overlay == NULL) {
        return;
    }

    const char *text = (cue_text != NULL && cue_text[0] != '\0')
                           ? cue_text
                           : blink_timer_break_prompt(false, 0);
    snprintf(overlay->cue_text, sizeof(overlay->cue_text), "%s", text);

    if (overlay->windows == NULL) {
        return;
    }

    for (guint i = 0; i < overlay->windows->len; i++) {
        OverlayWindow *ow = g_ptr_array_index(overlay->windows, i);
        if (ow != NULL && ow->cue_label != NULL) {
            gtk_label_set_text(GTK_LABEL(ow->cue_label), overlay->cue_text);
        }
    }
}

void blink_overlay_set_cycle_timing(BlinkOverlay *overlay,
                                    int64_t deadline_ms,
                                    int64_t total_ms) {
    if (overlay == NULL) {
        return;
    }
    overlay->deadline_ms = deadline_ms;
    overlay->total_ms = total_ms;
}

void blink_overlay_show(BlinkOverlay *overlay,
                        int64_t remaining_seconds,
                        double progress) {
    if (overlay == NULL) {
        return;
    }

    overlay->last_remaining_seconds = remaining_seconds;
    overlay->last_progress = clamp_progress(progress);

    if (overlay->visible) {
        blink_overlay_update(overlay, remaining_seconds, progress);
        return;
    }

    GdkScreen *screen = gdk_screen_get_default();
    bool composited = (screen != NULL && gdk_screen_is_composited(screen));

    overlay->visible = true;
    overlay->fading_out = false;
    cancel_fade(overlay);
    blink_overlay_hide_warning(overlay);

    if (overlay->windows != NULL && overlay->windows->len > 0) {
        /* Re-entering mid fade-out: reuse windows and restart ring ticks. */
        blink_overlay_update(overlay, remaining_seconds, progress);
        if (overlay->deadline_ms > 0 && overlay->total_ms > 0) {
            for (guint i = 0; i < overlay->windows->len; i++) {
                OverlayWindow *ow = g_ptr_array_index(overlay->windows, i);
                if (ow != NULL && ow->ring_area != NULL &&
                    ow->tick_cb_id == 0) {
                    ow->tick_cb_id = gtk_widget_add_tick_callback(
                        ow->ring_area, on_ring_tick, ow, NULL);
                }
            }
        }
    } else {
        overlay->opacity = composited ? 0.0 : 1.0;
        build_windows(overlay);
    }

    if (composited) {
        start_fade(overlay, 1.0, BLINK_FADE_IN_MS, false);
    } else {
        apply_opacity(overlay, 1.0);
    }
}

void blink_overlay_update(BlinkOverlay *overlay,
                          int64_t remaining_seconds,
                          double progress) {
    if (overlay == NULL) {
        return;
    }

    double clamped = clamp_progress(progress);
    overlay->last_remaining_seconds = remaining_seconds;
    overlay->last_progress = clamped;

    if (!overlay->visible || overlay->windows == NULL) {
        return;
    }

    for (guint i = 0; i < overlay->windows->len; i++) {
        OverlayWindow *ow = g_ptr_array_index(overlay->windows, i);
        if (ow != NULL) {
            apply_state_to_window(ow, remaining_seconds, clamped);
        }
    }
}

void blink_overlay_hide(BlinkOverlay *overlay) {
    if (overlay == NULL || !overlay->visible) {
        return;
    }

    cancel_rebuild(overlay);
    overlay->visible = false;
    overlay->deadline_ms = 0;
    overlay->total_ms = 0;
    stop_ring_ticks(overlay);

    GdkScreen *screen = gdk_screen_get_default();
    bool composited = (screen != NULL && gdk_screen_is_composited(screen));
    if (composited && overlay->windows != NULL && overlay->windows->len > 0) {
        start_fade(overlay, 0.0, BLINK_FADE_OUT_MS, true);
    } else {
        cancel_fade(overlay);
        overlay->fading_out = false;
        destroy_windows(overlay);
    }
}

bool blink_overlay_is_visible(const BlinkOverlay *overlay) {
    return overlay != NULL && overlay->visible;
}

static void position_warning_window(GtkWidget *win) {
    if (blink_wayland_layer_shell_supported()) {
        return;
    }
    GdkDisplay *display = gdk_display_get_default();
    if (display == NULL) {
        return;
    }

    GdkMonitor *monitor = gdk_display_get_primary_monitor(display);
    if (monitor == NULL && gdk_display_get_n_monitors(display) > 0) {
        monitor = gdk_display_get_monitor(display, 0);
    }
    if (monitor == NULL) {
        return;
    }

    GdkRectangle area;
    gdk_monitor_get_workarea(monitor, &area);
    int w = 0;
    int h = 0;
    gtk_window_get_size(GTK_WINDOW(win), &w, &h);
    if (w <= 0) {
        w = 240;
    }
    if (h <= 0) {
        h = 64;
    }

    int x = area.x + area.width - w - 24;
    int y = area.y + area.height - h - 24;
    if (x < area.x) {
        x = area.x;
    }
    if (y < area.y) {
        y = area.y;
    }
    gtk_window_move(GTK_WINDOW(win), x, y);
}

static void on_warning_size_allocate(GtkWidget *widget,
                                     GtkAllocation *allocation,
                                     gpointer user_data) {
    (void)allocation;
    (void)user_data;
    position_warning_window(widget);
}

static void update_warning_text(BlinkOverlay *overlay,
                                int64_t remaining_seconds) {
    if (overlay->warning_label == NULL) {
        return;
    }
    char buf[48];
    snprintf(buf, sizeof(buf), "Break in %lld s",
             (long long)(remaining_seconds > 0 ? remaining_seconds : 1));
    gtk_label_set_text(GTK_LABEL(overlay->warning_label), buf);
}

void blink_overlay_show_warning(BlinkOverlay *overlay,
                                int64_t remaining_seconds) {
    if (overlay == NULL || overlay->visible) {
        return;
    }

    if (overlay->warning_window != NULL) {
        update_warning_text(overlay, remaining_seconds);
        return;
    }

    GdkScreen *screen = gdk_screen_get_default();
    ensure_css(overlay, screen);

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "Blink Warning");
    GdkDisplay *display = gdk_display_get_default();
    GdkMonitor *monitor = NULL;
    if (display != NULL) {
        monitor = gdk_display_get_primary_monitor(display);
        if (monitor == NULL && gdk_display_get_n_monitors(display) > 0) {
            monitor = gdk_display_get_monitor(display, 0);
        }
    }
    overlay->warning_layer_shell =
        blink_wayland_prepare_warning_window(GTK_WINDOW(win), monitor);
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(win), TRUE);
    gtk_window_stick(GTK_WINDOW(win));
    gtk_window_set_accept_focus(GTK_WINDOW(win), FALSE);
    gtk_window_set_focus_on_map(GTK_WINDOW(win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_NOTIFICATION);
    gtk_widget_set_app_paintable(win, TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(win),
                                "blink-warning");

    if (screen != NULL && gdk_screen_is_composited(screen)) {
        GdkVisual *visual = gdk_screen_get_rgba_visual(screen);
        if (visual != NULL) {
            gtk_widget_set_visual(win, visual);
        }
    }

    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_style_context_add_class(gtk_widget_get_style_context(card),
                                "blink-warning-card");

    GtkWidget *dot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_valign(dot, GTK_ALIGN_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(dot),
                                "blink-warning-dot");

    GtkWidget *text_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *title = gtk_label_new("");
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(title),
                                "blink-warning-title");
    PangoAttrList *attrs = pango_attr_list_new();
    pango_attr_list_insert(attrs, pango_attr_font_features_new("tnum=1"));
    gtk_label_set_attributes(GTK_LABEL(title), attrs);
    pango_attr_list_unref(attrs);

    GtkWidget *sub = gtk_label_new("Look far away soon");
    gtk_widget_set_halign(sub, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(sub),
                                "blink-warning-subtitle");

    gtk_box_pack_start(GTK_BOX(text_box), title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(text_box), sub, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), dot, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), text_box, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(win), card);

    g_signal_connect(win, "size-allocate",
                     G_CALLBACK(on_warning_size_allocate), NULL);

    overlay->warning_window = win;
    overlay->warning_label = title;
    update_warning_text(overlay, remaining_seconds);
    gtk_widget_show_all(win);
    position_warning_window(win);
}

void blink_overlay_hide_warning(BlinkOverlay *overlay) {
    if (overlay == NULL || overlay->warning_window == NULL) {
        return;
    }

    gtk_widget_destroy(overlay->warning_window);
    overlay->warning_window = NULL;
    overlay->warning_label = NULL;
    overlay->warning_layer_shell = false;
}

bool blink_overlay_is_warning_visible(const BlinkOverlay *overlay) {
    return overlay != NULL && overlay->warning_window != NULL;
}

void blink_overlay_free(BlinkOverlay *overlay) {
    if (overlay == NULL) {
        return;
    }

    cancel_rebuild(overlay);
    cancel_fade(overlay);
    blink_overlay_hide_warning(overlay);
    overlay->fading_out = false;
    overlay->visible = false;
    overlay->deadline_ms = 0;
    overlay->total_ms = 0;
    destroy_windows(overlay);

    if (overlay->css_screen != NULL &&
        overlay->screen_monitors_changed_id != 0) {
        g_signal_handler_disconnect(overlay->css_screen,
                                    overlay->screen_monitors_changed_id);
        overlay->screen_monitors_changed_id = 0;
    }

    if (overlay->display != NULL) {
        if (overlay->monitor_added_id != 0) {
            g_signal_handler_disconnect(overlay->display,
                                        overlay->monitor_added_id);
            overlay->monitor_added_id = 0;
        }
        if (overlay->monitor_removed_id != 0) {
            g_signal_handler_disconnect(overlay->display,
                                        overlay->monitor_removed_id);
            overlay->monitor_removed_id = 0;
        }
        overlay->display = NULL;
    }

    if (overlay->windows != NULL) {
        g_ptr_array_free(overlay->windows, TRUE);
        overlay->windows = NULL;
    }

    if (overlay->css_provider != NULL) {
        if (overlay->css_screen != NULL) {
            gtk_style_context_remove_provider_for_screen(
                overlay->css_screen,
                GTK_STYLE_PROVIDER(overlay->css_provider));
        }
        g_object_unref(overlay->css_provider);
        overlay->css_provider = NULL;
        overlay->css_screen = NULL;
    }

    free(overlay);
}
