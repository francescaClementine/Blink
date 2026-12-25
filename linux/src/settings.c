#include "settings.h"

#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <stdlib.h>

struct BlinkSettings {
    GtkWidget *window;
    GtkWidget *work_spin;
    GtkWidget *break_spin;
    GtkWidget *snooze_spin;
    GtkWidget *sound_switch;
    GtkWidget *strict_switch;
    GtkWidget *stretch_switch;
    GtkWidget *rotating_prompts_switch;
    GtkWidget *autostart_switch;
    BlinkConfig draft;
    BlinkSettingsCallbacks callbacks;
};

static double clamp_double(double val, double min_val, double max_val) {
    if (val < min_val) {
        return min_val;
    }
    if (val > max_val) {
        return max_val;
    }
    return val;
}

static GtkWidget *add_spin_row(GtkGrid *grid,
                               int row,
                               const char *label_text,
                               double min_val,
                               double max_val,
                               double step,
                               double initial_val) {
    GtkWidget *label = gtk_label_new(label_text);
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_widget_set_hexpand(label, TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(label),
                                "blink-row-label");

    GtkWidget *spin = gtk_spin_button_new_with_range(min_val, max_val, step);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(spin), TRUE);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin),
                              clamp_double(initial_val, min_val, max_val));
    gtk_widget_set_halign(spin, GTK_ALIGN_END);

    gtk_grid_attach(grid, label, 0, row, 1, 1);
    gtk_grid_attach(grid, spin, 1, row, 1, 1);
    return spin;
}

static GtkWidget *add_switch_row(GtkGrid *grid,
                                 int row,
                                 const char *label_text,
                                 bool initial_val) {
    GtkWidget *label = gtk_label_new(label_text);
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_widget_set_hexpand(label, TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(label),
                                "blink-row-label");

    GtkWidget *sw = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(sw), initial_val ? TRUE : FALSE);
    gtk_widget_set_halign(sw, GTK_ALIGN_END);
    gtk_widget_set_valign(sw, GTK_ALIGN_CENTER);

    gtk_grid_attach(grid, label, 0, row, 1, 1);
    gtk_grid_attach(grid, sw, 1, row, 1, 1);
    return sw;
}

static void on_window_destroy(GtkWidget *widget, gpointer user_data) {
    (void)widget;
    BlinkSettings *settings = user_data;
    settings->window = NULL;
    settings->work_spin = NULL;
    settings->break_spin = NULL;
    settings->snooze_spin = NULL;
    settings->sound_switch = NULL;
    settings->strict_switch = NULL;
    settings->stretch_switch = NULL;
    settings->rotating_prompts_switch = NULL;
    settings->autostart_switch = NULL;
}

static gboolean on_key_press(GtkWidget *widget,
                             GdkEventKey *event,
                             gpointer user_data) {
    (void)widget;
    BlinkSettings *settings = user_data;
    if (event != NULL && event->keyval == GDK_KEY_Escape &&
        settings->window != NULL) {
        gtk_widget_destroy(settings->window);
        return TRUE;
    }
    return FALSE;
}

static void on_cancel_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkSettings *settings = user_data;
    if (settings->window != NULL) {
        gtk_widget_destroy(settings->window);
    }
}

static void on_save_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkSettings *settings = user_data;

    gtk_spin_button_update(GTK_SPIN_BUTTON(settings->work_spin));
    gtk_spin_button_update(GTK_SPIN_BUTTON(settings->break_spin));
    gtk_spin_button_update(GTK_SPIN_BUTTON(settings->snooze_spin));

    BlinkConfig saved = settings->draft;
    saved.work_seconds =
        (int64_t)gtk_spin_button_get_value_as_int(
            GTK_SPIN_BUTTON(settings->work_spin)) *
        60;
    saved.break_seconds = (int64_t)gtk_spin_button_get_value_as_int(
        GTK_SPIN_BUTTON(settings->break_spin));
    saved.snooze_seconds =
        (int64_t)gtk_spin_button_get_value_as_int(
            GTK_SPIN_BUTTON(settings->snooze_spin)) *
        60;
    saved.sound_enabled =
        gtk_switch_get_active(GTK_SWITCH(settings->sound_switch)) != FALSE;
    saved.strict_mode =
        gtk_switch_get_active(GTK_SWITCH(settings->strict_switch)) != FALSE;
    saved.stretch_reminder_enabled =
        gtk_switch_get_active(GTK_SWITCH(settings->stretch_switch)) != FALSE;
    saved.rotating_prompts =
        gtk_switch_get_active(GTK_SWITCH(settings->rotating_prompts_switch)) !=
        FALSE;
    saved.start_on_login =
        gtk_switch_get_active(GTK_SWITCH(settings->autostart_switch)) != FALSE;
    blink_config_sanitize(&saved);

    if (settings->callbacks.on_save != NULL) {
        settings->callbacks.on_save(&saved, settings->callbacks.user_data);
    }
    if (settings->window != NULL) {
        gtk_widget_destroy(settings->window);
    }
}

BlinkSettings *blink_settings_new(const BlinkSettingsCallbacks *callbacks) {
    BlinkSettings *settings = calloc(1, sizeof(*settings));
    if (settings == NULL) {
        return NULL;
    }

    if (callbacks != NULL) {
        settings->callbacks = *callbacks;
    }
    blink_config_set_defaults(&settings->draft);
    return settings;
}

void blink_settings_show(BlinkSettings *settings, const BlinkConfig *current) {
    if (settings == NULL) {
        return;
    }

    if (settings->window != NULL) {
        gtk_window_present(GTK_WINDOW(settings->window));
        return;
    }

    if (current != NULL) {
        settings->draft = *current;
    } else {
        blink_config_set_defaults(&settings->draft);
    }

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "Blink Settings");
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_position(GTK_WINDOW(win), GTK_WIN_POS_CENTER);
    gtk_window_set_default_size(GTK_WINDOW(win), 420, -1);
    gtk_container_set_border_width(GTK_CONTAINER(win), 24);
    gtk_style_context_add_class(gtk_widget_get_style_context(win),
                                "blink-dialog");

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 18);
    gtk_container_add(GTK_CONTAINER(win), root);

    GtkWidget *header = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *title = gtk_label_new("Settings");
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(title),
                                "blink-dialog-title");
    GtkWidget *subtitle =
        gtk_label_new("Saved to ~/.config/blink/config.ini");
    gtk_widget_set_halign(subtitle, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(subtitle),
                                "blink-dialog-subtitle");
    gtk_box_pack_start(GTK_BOX(header), title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(header), subtitle, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), header, FALSE, FALSE, 0);

    GtkWidget *durations_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_style_context_add_class(gtk_widget_get_style_context(durations_card),
                                "blink-card");
    GtkWidget *durations_heading = gtk_label_new("SCHEDULE");
    gtk_widget_set_halign(durations_heading, GTK_ALIGN_START);
    gtk_style_context_add_class(
        gtk_widget_get_style_context(durations_heading), "blink-section-label");
    gtk_box_pack_start(GTK_BOX(durations_card), durations_heading, FALSE, FALSE,
                       0);

    GtkWidget *durations_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(durations_grid), 12);
    gtk_grid_set_column_spacing(GTK_GRID(durations_grid), 20);
    gtk_box_pack_start(GTK_BOX(durations_card), durations_grid, FALSE, FALSE,
                       0);

    double work_mins = (double)((settings->draft.work_seconds + 30) / 60);
    double snooze_mins = (double)((settings->draft.snooze_seconds + 30) / 60);

    settings->work_spin =
        add_spin_row(GTK_GRID(durations_grid), 0, "Work interval (minutes)", 1,
                     120, 1, work_mins);
    settings->break_spin =
        add_spin_row(GTK_GRID(durations_grid), 1, "Break duration (seconds)", 5,
                     300, 5, (double)settings->draft.break_seconds);
    settings->snooze_spin =
        add_spin_row(GTK_GRID(durations_grid), 2, "Snooze duration (minutes)",
                     1, 60, 1, snooze_mins);

    gtk_box_pack_start(GTK_BOX(root), durations_card, FALSE, FALSE, 0);

    GtkWidget *prefs_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_style_context_add_class(gtk_widget_get_style_context(prefs_card),
                                "blink-card");
    GtkWidget *prefs_heading = gtk_label_new("PREFERENCES");
    gtk_widget_set_halign(prefs_heading, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(prefs_heading),
                                "blink-section-label");
    gtk_box_pack_start(GTK_BOX(prefs_card), prefs_heading, FALSE, FALSE, 0);

    GtkWidget *prefs_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(prefs_grid), 14);
    gtk_grid_set_column_spacing(GTK_GRID(prefs_grid), 20);
    gtk_box_pack_start(GTK_BOX(prefs_card), prefs_grid, FALSE, FALSE, 0);

    settings->sound_switch =
        add_switch_row(GTK_GRID(prefs_grid), 0, "Play sound on break start",
                       settings->draft.sound_enabled);
    settings->strict_switch =
        add_switch_row(GTK_GRID(prefs_grid), 1, "Strict mode (hide Skip)",
                       settings->draft.strict_mode);
    settings->stretch_switch =
        add_switch_row(GTK_GRID(prefs_grid), 2,
                       "Remind to stretch every 60 min",
                       settings->draft.stretch_reminder_enabled);
    settings->rotating_prompts_switch =
        add_switch_row(GTK_GRID(prefs_grid), 3, "Rotate break prompts",
                       settings->draft.rotating_prompts);
    settings->autostart_switch =
        add_switch_row(GTK_GRID(prefs_grid), 4, "Start on login",
                       settings->draft.start_on_login);

    gtk_box_pack_start(GTK_BOX(root), prefs_card, FALSE, FALSE, 0);

    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_halign(buttons, GTK_ALIGN_END);

    GtkWidget *cancel_btn = gtk_button_new_with_label("Cancel");
    gtk_style_context_add_class(gtk_widget_get_style_context(cancel_btn),
                                "blink-btn");
    GtkWidget *save_btn = gtk_button_new_with_label("Save");
    gtk_style_context_add_class(gtk_widget_get_style_context(save_btn),
                                "blink-btn");
    gtk_style_context_add_class(gtk_widget_get_style_context(save_btn),
                                "blink-btn-primary");

    gtk_box_pack_start(GTK_BOX(buttons), cancel_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons), save_btn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(root), buttons, FALSE, FALSE, 0);

    g_signal_connect(win, "destroy", G_CALLBACK(on_window_destroy), settings);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key_press),
                     settings);
    g_signal_connect(cancel_btn, "clicked", G_CALLBACK(on_cancel_clicked),
                     settings);
    g_signal_connect(save_btn, "clicked", G_CALLBACK(on_save_clicked),
                     settings);

    settings->window = win;
    gtk_widget_show_all(win);
}

void blink_settings_free(BlinkSettings *settings) {
    if (settings == NULL) {
        return;
    }

    if (settings->window != NULL) {
        gtk_widget_destroy(settings->window);
        settings->window = NULL;
    }
    free(settings);
}
