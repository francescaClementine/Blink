#include "stats_window.h"

#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>

#define BLINK_STATS_WEEK_DAYS 7

typedef struct {
    GtkWidget *date;
    GtkWidget *active;
    GtkWidget *completed;
    GtkWidget *skipped;
    GtkWidget *snoozed;
} DayRowWidgets;

struct BlinkStatsWindow {
    GtkWidget *window;
    GtkWidget *date_label;
    GtkWidget *active_label;
    GtkWidget *completed_label;
    GtkWidget *skipped_label;
    GtkWidget *snoozed_label;
    DayRowWidgets week_rows[BLINK_STATS_WEEK_DAYS];
    DayRowWidgets total_row;
};

static void format_active_time(int64_t seconds, char *buf, size_t buf_size) {
    if (seconds < 0) {
        seconds = 0;
    }
    if (seconds >= 3600) {
        snprintf(buf, buf_size, "%lldh %02lldm", (long long)(seconds / 3600),
                 (long long)((seconds % 3600) / 60));
    } else if (seconds >= 60) {
        int64_t mins = seconds / 60;
        int64_t secs = seconds % 60;
        if (secs == 0) {
            snprintf(buf, buf_size, "%lldm", (long long)mins);
        } else {
            snprintf(buf, buf_size, "%lldm %02llds", (long long)mins,
                     (long long)secs);
        }
    } else {
        snprintf(buf, buf_size, "%llds", (long long)seconds);
    }
}

static void apply_tabular_nums(GtkWidget *label) {
    PangoAttrList *attrs = pango_attr_list_new();
    pango_attr_list_insert(attrs, pango_attr_font_features_new("tnum=1"));
    gtk_label_set_attributes(GTK_LABEL(label), attrs);
    pango_attr_list_unref(attrs);
}

static GtkWidget *add_metric_row(GtkGrid *grid,
                                 int row,
                                 const char *label_text,
                                 const char *value_class) {
    GtkWidget *key = gtk_label_new(label_text);
    gtk_widget_set_halign(key, GTK_ALIGN_START);
    gtk_widget_set_hexpand(key, TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(key),
                                "blink-row-label");

    GtkWidget *val = gtk_label_new("0");
    gtk_widget_set_halign(val, GTK_ALIGN_END);
    gtk_style_context_add_class(gtk_widget_get_style_context(val), value_class);
    apply_tabular_nums(val);

    gtk_grid_attach(grid, key, 0, row, 1, 1);
    gtk_grid_attach(grid, val, 1, row, 1, 1);
    return val;
}

static GtkWidget *make_cell(const char *text,
                            GtkAlign align,
                            const char *css_class,
                            bool tabular) {
    GtkWidget *label = gtk_label_new(text);
    gtk_widget_set_halign(label, align);
    gtk_style_context_add_class(gtk_widget_get_style_context(label), css_class);
    if (tabular) {
        apply_tabular_nums(label);
    }
    return label;
}

static DayRowWidgets attach_day_row(GtkGrid *grid,
                                    int row,
                                    const char *css_class) {
    DayRowWidgets w;
    w.date = make_cell("", GTK_ALIGN_START, css_class, false);
    gtk_widget_set_hexpand(w.date, TRUE);
    w.active = make_cell("", GTK_ALIGN_END, css_class, true);
    w.completed = make_cell("", GTK_ALIGN_END, css_class, true);
    w.skipped = make_cell("", GTK_ALIGN_END, css_class, true);
    w.snoozed = make_cell("", GTK_ALIGN_END, css_class, true);

    gtk_grid_attach(grid, w.date, 0, row, 1, 1);
    gtk_grid_attach(grid, w.active, 1, row, 1, 1);
    gtk_grid_attach(grid, w.completed, 2, row, 1, 1);
    gtk_grid_attach(grid, w.skipped, 3, row, 1, 1);
    gtk_grid_attach(grid, w.snoozed, 4, row, 1, 1);
    return w;
}

static void fill_day_row(const DayRowWidgets *w,
                         const char *date_text,
                         int64_t active_s,
                         int64_t completed,
                         int64_t skipped,
                         int64_t snoozed) {
    char buf[32];
    gtk_label_set_text(GTK_LABEL(w->date), date_text);

    if (active_s > 0) {
        format_active_time(active_s, buf, sizeof(buf));
    } else {
        snprintf(buf, sizeof(buf), "0s");
    }
    gtk_label_set_text(GTK_LABEL(w->active), buf);

    snprintf(buf, sizeof(buf), "%lld", (long long)completed);
    gtk_label_set_text(GTK_LABEL(w->completed), buf);

    snprintf(buf, sizeof(buf), "%lld", (long long)skipped);
    gtk_label_set_text(GTK_LABEL(w->skipped), buf);

    snprintf(buf, sizeof(buf), "%lld", (long long)snoozed);
    gtk_label_set_text(GTK_LABEL(w->snoozed), buf);
}

static void populate_stats(BlinkStatsWindow *sw, const BlinkStats *stats) {
    char date_buf[16];
    blink_date_format(stats->today, date_buf, sizeof(date_buf));
    gtk_label_set_text(GTK_LABEL(sw->date_label), date_buf);

    const BlinkDailyStats *today = blink_stats_today(stats);
    int64_t active_s = today != NULL ? today->active_seconds : 0;
    int64_t completed = today != NULL ? today->completed_breaks : 0;
    int64_t skipped = today != NULL ? today->skipped_breaks : 0;
    int64_t snoozed = today != NULL ? today->snoozed_breaks : 0;

    char buf[32];
    format_active_time(active_s, buf, sizeof(buf));
    gtk_label_set_text(GTK_LABEL(sw->active_label), buf);

    snprintf(buf, sizeof(buf), "%lld", (long long)completed);
    gtk_label_set_text(GTK_LABEL(sw->completed_label), buf);

    snprintf(buf, sizeof(buf), "%lld", (long long)skipped);
    gtk_label_set_text(GTK_LABEL(sw->skipped_label), buf);

    snprintf(buf, sizeof(buf), "%lld", (long long)snoozed);
    gtk_label_set_text(GTK_LABEL(sw->snoozed_label), buf);

    BlinkDailyStats week[BLINK_STATS_WEEK_DAYS];
    blink_stats_get_last_n_days(stats, stats->today, BLINK_STATS_WEEK_DAYS,
                                week);

    int64_t total_active = 0;
    int64_t total_completed = 0;
    int64_t total_skipped = 0;
    int64_t total_snoozed = 0;

    /* Display newest day first so Today appears at the top. */
    for (int i = 0; i < BLINK_STATS_WEEK_DAYS; i++) {
        const BlinkDailyStats *d = &week[BLINK_STATS_WEEK_DAYS - 1 - i];
        blink_date_format(d->date, date_buf, sizeof(date_buf));
        char label[32];
        if (i == 0) {
            snprintf(label, sizeof(label), "%s (today)", date_buf);
        } else {
            snprintf(label, sizeof(label), "%s", date_buf);
        }

        fill_day_row(&sw->week_rows[i], label, d->active_seconds,
                     d->completed_breaks, d->skipped_breaks, d->snoozed_breaks);

        total_active += d->active_seconds;
        total_completed += d->completed_breaks;
        total_skipped += d->skipped_breaks;
        total_snoozed += d->snoozed_breaks;
    }

    fill_day_row(&sw->total_row, "7-day total", total_active, total_completed,
                 total_skipped, total_snoozed);
}

static void on_window_destroy(GtkWidget *widget, gpointer user_data) {
    (void)widget;
    BlinkStatsWindow *sw = user_data;
    *sw = (BlinkStatsWindow){0};
}

static gboolean on_key_press(GtkWidget *widget,
                             GdkEventKey *event,
                             gpointer user_data) {
    (void)widget;
    BlinkStatsWindow *sw = user_data;
    if (event != NULL && event->keyval == GDK_KEY_Escape &&
        sw->window != NULL) {
        gtk_widget_destroy(sw->window);
        return TRUE;
    }
    return FALSE;
}

static void on_close_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkStatsWindow *sw = user_data;
    if (sw->window != NULL) {
        gtk_widget_destroy(sw->window);
    }
}

BlinkStatsWindow *blink_stats_window_new(void) {
    return calloc(1, sizeof(BlinkStatsWindow));
}

void blink_stats_window_show(BlinkStatsWindow *sw, const BlinkStats *stats) {
    if (sw == NULL || stats == NULL) {
        return;
    }

    if (sw->window != NULL) {
        populate_stats(sw, stats);
        gtk_window_present(GTK_WINDOW(sw->window));
        return;
    }

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "Blink Stats");
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_position(GTK_WINDOW(win), GTK_WIN_POS_CENTER);
    gtk_window_set_default_size(GTK_WINDOW(win), 480, -1);
    gtk_container_set_border_width(GTK_CONTAINER(win), 24);
    gtk_style_context_add_class(gtk_widget_get_style_context(win),
                                "blink-dialog");

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 18);
    gtk_container_add(GTK_CONTAINER(win), root);

    GtkWidget *header = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *title_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *title = gtk_label_new("Stats");
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(title),
                                "blink-dialog-title");
    sw->date_label = gtk_label_new("");
    gtk_widget_set_halign(sw->date_label, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(sw->date_label),
                                "blink-dialog-subtitle");
    gtk_box_pack_start(GTK_BOX(title_box), title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(title_box), sw->date_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(header), title_box, TRUE, TRUE, 0);

    GtkWidget *stack = gtk_stack_new();
    GtkWidget *switcher = gtk_stack_switcher_new();
    gtk_stack_switcher_set_stack(GTK_STACK_SWITCHER(switcher),
                                 GTK_STACK(stack));
    gtk_widget_set_valign(switcher, GTK_ALIGN_CENTER);
    gtk_box_pack_end(GTK_BOX(header), switcher, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(root), header, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), stack, TRUE, TRUE, 0);

    /* Today view */
    GtkWidget *today_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);

    GtkWidget *hero_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_style_context_add_class(gtk_widget_get_style_context(hero_card),
                                "blink-card");
    GtkWidget *hero_heading = gtk_label_new("ACTIVE SCREEN TIME");
    gtk_widget_set_halign(hero_heading, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(hero_heading),
                                "blink-section-label");
    sw->active_label = gtk_label_new("0s");
    gtk_widget_set_halign(sw->active_label, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(sw->active_label),
                                "blink-stat-hero");
    apply_tabular_nums(sw->active_label);
    gtk_box_pack_start(GTK_BOX(hero_card), hero_heading, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hero_card), sw->active_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(today_box), hero_card, FALSE, FALSE, 0);

    GtkWidget *breaks_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_style_context_add_class(gtk_widget_get_style_context(breaks_card),
                                "blink-card");
    GtkWidget *breaks_heading = gtk_label_new("BREAKS");
    gtk_widget_set_halign(breaks_heading, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(breaks_heading),
                                "blink-section-label");
    gtk_box_pack_start(GTK_BOX(breaks_card), breaks_heading, FALSE, FALSE, 0);

    GtkWidget *today_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(today_grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(today_grid), 24);
    sw->completed_label = add_metric_row(GTK_GRID(today_grid), 0, "Completed",
                                         "blink-stat-value-accent");
    sw->skipped_label =
        add_metric_row(GTK_GRID(today_grid), 1, "Skipped", "blink-stat-value");
    sw->snoozed_label =
        add_metric_row(GTK_GRID(today_grid), 2, "Snoozed", "blink-stat-value");
    gtk_box_pack_start(GTK_BOX(breaks_card), today_grid, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(today_box), breaks_card, FALSE, FALSE, 0);

    gtk_stack_add_titled(GTK_STACK(stack), today_box, "today", "Today");

    /* 7-day view */
    GtkWidget *week_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(week_card),
                                "blink-card");
    GtkWidget *week_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(week_grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(week_grid), 18);

    gtk_grid_attach(
        GTK_GRID(week_grid),
        make_cell("DATE", GTK_ALIGN_START, "blink-table-header", false), 0, 0,
        1, 1);
    gtk_grid_attach(
        GTK_GRID(week_grid),
        make_cell("ACTIVE", GTK_ALIGN_END, "blink-table-header", false), 1, 0,
        1, 1);
    gtk_grid_attach(
        GTK_GRID(week_grid),
        make_cell("DONE", GTK_ALIGN_END, "blink-table-header", false), 2, 0, 1,
        1);
    gtk_grid_attach(
        GTK_GRID(week_grid),
        make_cell("SKIP", GTK_ALIGN_END, "blink-table-header", false), 3, 0, 1,
        1);
    gtk_grid_attach(
        GTK_GRID(week_grid),
        make_cell("SNOOZE", GTK_ALIGN_END, "blink-table-header", false), 4, 0,
        1, 1);

    for (int i = 0; i < BLINK_STATS_WEEK_DAYS; i++) {
        const char *row_cls =
            (i == 0) ? "blink-table-today" : "blink-table-cell";
        sw->week_rows[i] = attach_day_row(GTK_GRID(week_grid), i + 1, row_cls);
    }

    gtk_grid_attach(GTK_GRID(week_grid),
                    gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), 0,
                    BLINK_STATS_WEEK_DAYS + 1, 5, 1);
    sw->total_row = attach_day_row(GTK_GRID(week_grid),
                                   BLINK_STATS_WEEK_DAYS + 2,
                                   "blink-table-total");

    gtk_box_pack_start(GTK_BOX(week_card), week_grid, TRUE, TRUE, 0);
    gtk_stack_add_titled(GTK_STACK(stack), week_card, "week", "7 days");

    GtkWidget *close_btn = gtk_button_new_with_label("Close");
    gtk_widget_set_halign(close_btn, GTK_ALIGN_END);
    gtk_style_context_add_class(gtk_widget_get_style_context(close_btn),
                                "blink-btn");
    gtk_box_pack_end(GTK_BOX(root), close_btn, FALSE, FALSE, 0);

    g_signal_connect(win, "destroy", G_CALLBACK(on_window_destroy), sw);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key_press), sw);
    g_signal_connect(close_btn, "clicked", G_CALLBACK(on_close_clicked), sw);

    sw->window = win;
    populate_stats(sw, stats);
    gtk_widget_show_all(win);
}

void blink_stats_window_free(BlinkStatsWindow *sw) {
    if (sw == NULL) {
        return;
    }

    if (sw->window != NULL) {
        gtk_widget_destroy(sw->window);
        sw->window = NULL;
    }
    free(sw);
}
