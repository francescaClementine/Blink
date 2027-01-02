#include "settings.h"
#include "presets.h"

#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <pango/pango.h>
#include <stdlib.h>
#include "hydration.h"
#include <string.h>

struct BlinkSettings {
    GtkWidget *window;
    GtkWidget *work_spin;
    GtkWidget *break_spin;
    GtkWidget *snooze_spin;
    GtkWidget *water_spin;
    GtkWidget *sound_switch;
    GtkWidget *sound_file_btn;
    GtkWidget *sound_clear_btn;
    GtkWidget *strict_switch;
    GtkWidget *stretch_switch;
    GtkWidget *rotating_prompts_switch;
    GtkWidget *autostart_switch;
    GtkWidget *break_note_entry;
    BlinkConfig draft;
    BlinkSettingsCallbacks callbacks;
    int water_goal_ml;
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

static void apply_preset(GtkButton *button, gpointer data) {
    BlinkSettings *settings = data;
    BlinkPreset preset = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "preset"));
    BlinkDurations d = blink_preset(preset);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(settings->work_spin), d.work_minutes);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(settings->break_spin), d.break_seconds);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(settings->snooze_spin), d.snooze_minutes);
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
    settings->sound_file_btn = NULL;
    settings->sound_clear_btn = NULL;
    settings->strict_switch = NULL;
    settings->stretch_switch = NULL;
    settings->rotating_prompts_switch = NULL;
    settings->autostart_switch = NULL;
    settings->break_note_entry = NULL;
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

static void update_sound_picker_ui(BlinkSettings *settings) {
    if (settings->sound_file_btn == NULL || settings->sound_clear_btn == NULL) {
        return;
    }

    bool has_custom = settings->draft.sound_path[0] != '\0';
    GtkWidget *btn_label = gtk_bin_get_child(GTK_BIN(settings->sound_file_btn));
    if (has_custom) {
        char *base = g_path_get_basename(settings->draft.sound_path);
        if (GTK_IS_LABEL(btn_label)) {
            gtk_label_set_text(GTK_LABEL(btn_label), base);
        } else {
            gtk_button_set_label(GTK_BUTTON(settings->sound_file_btn), base);
        }
        gtk_widget_set_tooltip_text(settings->sound_file_btn,
                                    settings->draft.sound_path);
        g_free(base);
    } else {
        if (GTK_IS_LABEL(btn_label)) {
            gtk_label_set_text(GTK_LABEL(btn_label), "Default chime");
        } else {
            gtk_button_set_label(GTK_BUTTON(settings->sound_file_btn),
                                 "Default chime");
        }
        gtk_widget_set_tooltip_text(settings->sound_file_btn,
                                    "Using default system chime");
    }

    gtk_widget_set_visible(settings->sound_clear_btn, has_custom ? TRUE : FALSE);
}

static void on_test_sound_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkSettings *settings = user_data;
    if (settings->callbacks.on_test_sound != NULL) {
        settings->callbacks.on_test_sound(settings->draft.sound_path,
                                           settings->callbacks.user_data);
    }
}

static void on_sound_file_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkSettings *settings = user_data;
    if (settings->window == NULL) {
        return;
    }

    GtkWidget *dialog = gtk_file_chooser_dialog_new(
        "Choose Break Sound", GTK_WINDOW(settings->window),
        GTK_FILE_CHOOSER_ACTION_OPEN, "Cancel", GTK_RESPONSE_CANCEL, "Select",
        GTK_RESPONSE_ACCEPT, NULL);

    GtkFileFilter *audio_filter = gtk_file_filter_new();
    gtk_file_filter_set_name(audio_filter, "Audio files (*.oga, *.ogg, *.wav)");
    gtk_file_filter_add_pattern(audio_filter, "*.oga");
    gtk_file_filter_add_pattern(audio_filter, "*.OGA");
    gtk_file_filter_add_pattern(audio_filter, "*.ogg");
    gtk_file_filter_add_pattern(audio_filter, "*.OGG");
    gtk_file_filter_add_pattern(audio_filter, "*.wav");
    gtk_file_filter_add_pattern(audio_filter, "*.WAV");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), audio_filter);
    gtk_file_chooser_set_filter(GTK_FILE_CHOOSER(dialog), audio_filter);

    if (settings->draft.sound_path[0] != '\0') {
        (void)gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(dialog),
                                            settings->draft.sound_path);
    }

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        char *filename =
            gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        if (filename != NULL) {
            if (strlen(filename) < sizeof(settings->draft.sound_path)) {
                g_strlcpy(settings->draft.sound_path, filename,
                          sizeof(settings->draft.sound_path));
            } else {
                g_warning("blink: selected sound path exceeds max length");
            }
            g_free(filename);
            update_sound_picker_ui(settings);
        }
    }

    gtk_widget_destroy(dialog);
}

static void on_sound_clear_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkSettings *settings = user_data;
    settings->draft.sound_path[0] = '\0';
    update_sound_picker_ui(settings);
}

static void on_export_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkSettings *settings = user_data;
    if (settings->callbacks.on_export_backup != NULL) {
        settings->callbacks.on_export_backup(GTK_WINDOW(settings->window),
                                             settings->callbacks.user_data);
    }
}

static void on_import_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkSettings *settings = user_data;
    if (settings->callbacks.on_import_backup != NULL) {
        settings->callbacks.on_import_backup(GTK_WINDOW(settings->window),
                                             settings->callbacks.user_data);
    }
}

static GtkWidget *create_backup_card(BlinkSettings *settings) {
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(card),
                                "blink-card");
    GtkWidget *label = gtk_label_new("Settings and stats");
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(label),
                                "blink-row-label");
    gtk_box_pack_start(GTK_BOX(card), label, TRUE, TRUE, 0);

    const struct {
        const char *label;
        const char *tooltip;
        GCallback callback;
    } actions[] = {
        {"Export backup", "Save your settings and stats to one file",
         G_CALLBACK(on_export_clicked)},
        {"Import backup", "Load a backup from this or another device",
         G_CALLBACK(on_import_clicked)},
    };
    for (size_t i = 0; i < G_N_ELEMENTS(actions); i++) {
        GtkWidget *button = gtk_button_new_with_label(actions[i].label);
        gtk_widget_set_tooltip_text(button, actions[i].tooltip);
        GtkStyleContext *style = gtk_widget_get_style_context(button);
        gtk_style_context_add_class(style, "blink-btn");
        gtk_style_context_add_class(style, "blink-btn-compact");
        g_signal_connect(button, "clicked", actions[i].callback, settings);
        gtk_box_pack_start(GTK_BOX(card), button, FALSE, FALSE, 0);
    }
    return card;
}

static void on_cancel_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkSettings *settings = user_data;
    if (settings->window != NULL) {
        gtk_widget_destroy(settings->window);
    }
}

static void on_setup_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkSettings *settings = user_data;
    gtk_widget_destroy(settings->window);
    if (settings->callbacks.on_open_setup != NULL) {
        settings->callbacks.on_open_setup(settings->callbacks.user_data);
    }
}

static void on_save_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkSettings *settings = user_data;

    gtk_spin_button_update(GTK_SPIN_BUTTON(settings->work_spin));
    gtk_spin_button_update(GTK_SPIN_BUTTON(settings->break_spin));
    gtk_spin_button_update(GTK_SPIN_BUTTON(settings->snooze_spin));
    gtk_spin_button_update(GTK_SPIN_BUTTON(settings->water_spin));

    if (settings->callbacks.on_water_goal != NULL) {
        settings->callbacks.on_water_goal(
            gtk_spin_button_get_value_as_int(
                GTK_SPIN_BUTTON(settings->water_spin)),
            settings->callbacks.user_data);
    }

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
    blink_config_set_break_note(&saved,
        gtk_entry_get_text(GTK_ENTRY(settings->break_note_entry)));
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

void blink_settings_set_water_goal(BlinkSettings *settings, int goal_ml) {
    if (settings != NULL) {
        settings->water_goal_ml = goal_ml;
    }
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

    /* Modal dialogs opened from here must not block Esc on a break. */
    GtkWindowGroup *group = gtk_window_group_new();
    gtk_window_group_add_window(group, GTK_WINDOW(win));
    g_object_unref(group);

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
    settings->water_spin =
        add_spin_row(GTK_GRID(durations_grid), 4, "Daily water goal (ml)",
                     HYDRATION_MIN_GOAL_ML, HYDRATION_MAX_GOAL_ML,
                     HYDRATION_GLASS_ML, settings->water_goal_ml);

    GtkWidget *presets = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    const char *names[] = {[GENTLE] = "Gentle", [BALANCED] = "Balanced", [FOCUS] = "Focus"};
    for (int i = GENTLE; i <= FOCUS; i++) {
        GtkWidget *button = gtk_button_new_with_label(names[i]);
        g_object_set_data(G_OBJECT(button), "preset", GINT_TO_POINTER(i));
        g_signal_connect(button, "clicked", G_CALLBACK(apply_preset), settings);
        gtk_box_pack_start(GTK_BOX(presets), button, TRUE, TRUE, 0);
    }
    gtk_grid_attach(GTK_GRID(durations_grid), presets, 0, 3, 2, 1);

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

    GtkWidget *sound_label = gtk_label_new("Play sound on break start");
    gtk_widget_set_halign(sound_label, GTK_ALIGN_START);
    gtk_widget_set_hexpand(sound_label, TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(sound_label),
                                "blink-row-label");

    GtkWidget *sound_controls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_halign(sound_controls, GTK_ALIGN_END);
    gtk_widget_set_valign(sound_controls, GTK_ALIGN_CENTER);

    GtkWidget *test_sound_btn = gtk_button_new_with_label("Test sound");
    gtk_style_context_add_class(gtk_widget_get_style_context(test_sound_btn),
                                "blink-btn");
    gtk_style_context_add_class(gtk_widget_get_style_context(test_sound_btn),
                                "blink-btn-compact");
    gtk_widget_set_valign(test_sound_btn, GTK_ALIGN_CENTER);

    settings->sound_switch = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(settings->sound_switch),
                          settings->draft.sound_enabled ? TRUE : FALSE);
    gtk_widget_set_valign(settings->sound_switch, GTK_ALIGN_CENTER);

    gtk_box_pack_start(GTK_BOX(sound_controls), test_sound_btn, FALSE, FALSE,
                       0);
    gtk_box_pack_start(GTK_BOX(sound_controls), settings->sound_switch, FALSE,
                       FALSE, 0);
    gtk_grid_attach(GTK_GRID(prefs_grid), sound_label, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(prefs_grid), sound_controls, 1, 0, 1, 1);

    GtkWidget *chime_label = gtk_label_new("Custom break chime");
    gtk_widget_set_halign(chime_label, GTK_ALIGN_START);
    gtk_widget_set_hexpand(chime_label, TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(chime_label),
                                "blink-row-label");

    GtkWidget *chime_controls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(chime_controls, GTK_ALIGN_END);
    gtk_widget_set_valign(chime_controls, GTK_ALIGN_CENTER);

    settings->sound_file_btn = gtk_button_new_with_label("Default chime");
    gtk_style_context_add_class(
        gtk_widget_get_style_context(settings->sound_file_btn), "blink-btn");
    gtk_style_context_add_class(
        gtk_widget_get_style_context(settings->sound_file_btn),
        "blink-btn-compact");
    GtkWidget *file_btn_label =
        gtk_bin_get_child(GTK_BIN(settings->sound_file_btn));
    if (GTK_IS_LABEL(file_btn_label)) {
        gtk_label_set_ellipsize(GTK_LABEL(file_btn_label),
                                PANGO_ELLIPSIZE_MIDDLE);
        gtk_label_set_max_width_chars(GTK_LABEL(file_btn_label), 18);
    }

    settings->sound_clear_btn = gtk_button_new_with_label("Reset");
    gtk_style_context_add_class(
        gtk_widget_get_style_context(settings->sound_clear_btn), "blink-btn");
    gtk_style_context_add_class(
        gtk_widget_get_style_context(settings->sound_clear_btn),
        "blink-btn-compact");
    gtk_widget_set_no_show_all(settings->sound_clear_btn, TRUE);

    gtk_box_pack_start(GTK_BOX(chime_controls), settings->sound_file_btn, FALSE,
                       FALSE, 0);
    gtk_box_pack_start(GTK_BOX(chime_controls), settings->sound_clear_btn,
                       FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(prefs_grid), chime_label, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(prefs_grid), chime_controls, 1, 1, 1, 1);

    settings->strict_switch =
        add_switch_row(GTK_GRID(prefs_grid), 2, "Strict mode (hide Skip)",
                       settings->draft.strict_mode);
    settings->stretch_switch =
        add_switch_row(GTK_GRID(prefs_grid), 3,
                       "Remind to stretch every 60 min",
                       settings->draft.stretch_reminder_enabled);
    settings->rotating_prompts_switch =
        add_switch_row(GTK_GRID(prefs_grid), 4, "Rotate break prompts",
                       settings->draft.rotating_prompts);
    settings->autostart_switch =
        add_switch_row(GTK_GRID(prefs_grid), 5, "Start on login",
                       settings->draft.start_on_login);

    GtkWidget *note_label = gtk_label_new("Personal break note (optional)");
    gtk_widget_set_halign(note_label, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(note_label),
                                "blink-row-label");
    settings->break_note_entry = gtk_entry_new();
    gtk_entry_set_max_length(GTK_ENTRY(settings->break_note_entry),
                             BLINK_BREAK_NOTE_MAX_CHARS);
    gtk_entry_set_placeholder_text(GTK_ENTRY(settings->break_note_entry),
                                   "e.g. Sit up straight");
    gtk_entry_set_text(GTK_ENTRY(settings->break_note_entry),
                       settings->draft.break_note);
    gtk_grid_attach(GTK_GRID(prefs_grid), note_label, 0, 5, 2, 1);
    gtk_grid_attach(GTK_GRID(prefs_grid), settings->break_note_entry, 0, 6, 2, 1);

    gtk_box_pack_start(GTK_BOX(root), prefs_card, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), create_backup_card(settings), FALSE,
                       FALSE, 0);

    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);

    GtkWidget *setup_btn = gtk_button_new_with_label("Setup guide");
    gtk_style_context_add_class(gtk_widget_get_style_context(setup_btn),
                                "blink-btn");
    GtkWidget *cancel_btn = gtk_button_new_with_label("Cancel");
    gtk_style_context_add_class(gtk_widget_get_style_context(cancel_btn),
                                "blink-btn");
    GtkWidget *save_btn = gtk_button_new_with_label("Save");
    gtk_style_context_add_class(gtk_widget_get_style_context(save_btn),
                                "blink-btn");
    gtk_style_context_add_class(gtk_widget_get_style_context(save_btn),
                                "blink-btn-primary");

    gtk_box_pack_start(GTK_BOX(buttons), setup_btn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(buttons), save_btn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(buttons), cancel_btn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(root), buttons, FALSE, FALSE, 0);

    g_signal_connect(win, "destroy", G_CALLBACK(on_window_destroy), settings);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key_press),
                     settings);
    g_signal_connect(test_sound_btn, "clicked",
                     G_CALLBACK(on_test_sound_clicked), settings);
    g_signal_connect(settings->sound_file_btn, "clicked",
                     G_CALLBACK(on_sound_file_clicked), settings);
    g_signal_connect(settings->sound_clear_btn, "clicked",
                     G_CALLBACK(on_sound_clear_clicked), settings);
    g_signal_connect(setup_btn, "clicked", G_CALLBACK(on_setup_clicked),
                     settings);
    g_signal_connect(cancel_btn, "clicked", G_CALLBACK(on_cancel_clicked),
                     settings);
    g_signal_connect(save_btn, "clicked", G_CALLBACK(on_save_clicked),
                     settings);

    settings->window = win;
    update_sound_picker_ui(settings);
    gtk_widget_show_all(win);
}

void blink_settings_close(BlinkSettings *settings) {
    if (settings != NULL && settings->window != NULL) {
        gtk_widget_destroy(settings->window);
    }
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
