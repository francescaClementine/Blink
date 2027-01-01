#include "onboarding.h"
#include "presets.h"

#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <stdlib.h>

#define STEP_COUNT 3
#define RHYTHM_COUNT (FOCUS + 1)

static const char *const step_names[STEP_COUNT] = {"care", "rhythm", "desk"};
static const char *const step_titles[STEP_COUNT] = {
    "What would you like to look after?",
    "Pick a starting rhythm",
    "Quick desk check",
};
static const char *const step_subtitles[STEP_COUNT] = {
    "Choose as many as you like.",
    "You can fine-tune this in Settings at any time.",
    "Optional. Tick what already feels right.",
};

struct BlinkOnboarding {
    GtkWidget *window;
    GtkWidget *progress_label;
    GtkWidget *title_label;
    GtkWidget *subtitle_label;
    GtkWidget *stack;
    GtkWidget *back_btn;
    GtkWidget *next_btn;
    GtkWidget *movement_check;
    GtkWidget *breathing_check;
    GtkWidget *hydration_check;
    GtkWidget *rhythm_radios[RHYTHM_COUNT];
    GtkWidget *desk_checks[BLINK_DESK_CHECK_COUNT];
    int step;
    BlinkConfig draft;
    bool track_water;
    BlinkOnboardingCallbacks callbacks;
};

static void add_class(GtkWidget *widget, const char *name) {
    gtk_style_context_add_class(gtk_widget_get_style_context(widget), name);
}

static GtkWidget *new_label(const char *text, const char *style_class) {
    GtkWidget *label = gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(label), 46);
    add_class(label, style_class);
    return label;
}

/* Give a check or radio button a title and a muted line underneath. */
static void set_choice_text(GtkWidget *button,
                            const char *title,
                            const char *detail) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_margin_start(box, 8);
    gtk_box_pack_start(GTK_BOX(box), new_label(title, "blink-row-label"), FALSE,
                       FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), new_label(detail, "blink-dialog-subtitle"),
                       FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(button), box);
}

static GtkWidget *add_check(GtkWidget *card,
                            const char *title,
                            const char *detail,
                            bool active) {
    GtkWidget *check = gtk_check_button_new();
    set_choice_text(check, title, detail);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(check), active);
    gtk_box_pack_start(GTK_BOX(card), check, FALSE, FALSE, 0);
    return check;
}

static GtkWidget *add_step_card(BlinkOnboarding *onboarding, int step) {
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    add_class(card, "blink-card");
    gtk_widget_set_valign(card, GTK_ALIGN_START);
    gtk_stack_add_named(GTK_STACK(onboarding->stack), card, step_names[step]);
    return card;
}

static void build_care_step(BlinkOnboarding *onboarding) {
    GtkWidget *card = add_step_card(onboarding, 0);
    GtkWidget *eyes = add_check(card, "Eyes",
                                "Regular look-away breaks. Always on.", true);
    gtk_widget_set_sensitive(eyes, FALSE);
    onboarding->movement_check =
        add_check(card, "Movement", "A reminder to stretch every 60 minutes.",
                  onboarding->draft.stretch_reminder_enabled);
    onboarding->breathing_check =
        add_check(card, "Breathing",
                  "Not available yet. Blink will remember your interest.",
                  onboarding->draft.care_breathing);
    onboarding->hydration_check =
        add_check(card, "Hydration",
                  "A daily water goal and a 60-minute reminder.",
                  onboarding->track_water);
}

static void build_rhythm_step(BlinkOnboarding *onboarding) {
    static const char *const names[RHYTHM_COUNT] = {
        [GENTLE] = "Gentle", [BALANCED] = "Balanced", [FOCUS] = "Focus"};
    const BlinkConfig *draft = &onboarding->draft;
    GtkWidget *card = add_step_card(onboarding, 1);

    BlinkPreset current = BALANCED;
    bool is_preset =
        blink_preset_find(draft->work_seconds, draft->break_seconds,
                          draft->snooze_seconds, &current);

    GtkWidget *group = NULL;
    for (int i = GENTLE; i <= FOCUS; i++) {
        BlinkDurations d = blink_preset((BlinkPreset)i);
        char *detail = g_strdup_printf("Every %d minutes, rest for %d seconds.",
                                       d.work_minutes, d.break_seconds);
        GtkWidget *radio =
            gtk_radio_button_new_from_widget(GTK_RADIO_BUTTON(group));
        set_choice_text(radio, names[i], detail);
        g_free(detail);
        gtk_box_pack_start(GTK_BOX(card), radio, FALSE, FALSE, 0);
        onboarding->rhythm_radios[i] = radio;
        group = radio;
    }

    if (is_preset) {
        gtk_toggle_button_set_active(
            GTK_TOGGLE_BUTTON(onboarding->rhythm_radios[current]), TRUE);
        return;
    }

    /* Never replace a schedule the user tuned by hand unless they ask to. */
    GtkWidget *keep = gtk_radio_button_new_from_widget(GTK_RADIO_BUTTON(group));
    set_choice_text(keep, "Keep my schedule",
                    "Leave the timings from Settings as they are.");
    gtk_box_pack_start(GTK_BOX(card), keep, FALSE, FALSE, 0);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(keep), TRUE);
}

static void build_desk_step(BlinkOnboarding *onboarding) {
    static const char *const items[BLINK_DESK_CHECK_COUNT][2] = {
        {"Screen at eye level", "The top edge sits level with your eyes."},
        {"About an arm's length away", "Your fingertips just reach the screen."},
        {"Relaxed shoulders", "Shoulders down, elbows close to your sides."},
        {"Comfortable brightness", "The screen matches the light in the room."},
    };
    GtkWidget *card = add_step_card(onboarding, 2);
    for (int i = 0; i < BLINK_DESK_CHECK_COUNT; i++) {
        onboarding->desk_checks[i] =
            add_check(card, items[i][0], items[i][1],
                      (onboarding->draft.desk_check & (1 << i)) != 0);
    }
}

static void show_step(BlinkOnboarding *onboarding, int step) {
    onboarding->step = step;
    char *progress = g_strdup_printf("STEP %d OF %d", step + 1, STEP_COUNT);
    gtk_label_set_text(GTK_LABEL(onboarding->progress_label), progress);
    g_free(progress);
    gtk_label_set_text(GTK_LABEL(onboarding->title_label), step_titles[step]);
    gtk_label_set_text(GTK_LABEL(onboarding->subtitle_label),
                       step_subtitles[step]);
    gtk_stack_set_visible_child_name(GTK_STACK(onboarding->stack),
                                     step_names[step]);
    gtk_widget_set_visible(onboarding->back_btn, step > 0);
    gtk_button_set_label(GTK_BUTTON(onboarding->next_btn),
                         step == STEP_COUNT - 1 ? "Done" : "Next");
}

static bool is_checked(GtkWidget *button) {
    return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)) != FALSE;
}

static void collect_choices(BlinkOnboarding *onboarding) {
    BlinkConfig *draft = &onboarding->draft;
    draft->stretch_reminder_enabled = is_checked(onboarding->movement_check);
    draft->care_breathing = is_checked(onboarding->breathing_check);
    onboarding->track_water = is_checked(onboarding->hydration_check);

    for (int i = GENTLE; i <= FOCUS; i++) {
        if (is_checked(onboarding->rhythm_radios[i])) {
            BlinkDurations d = blink_preset((BlinkPreset)i);
            draft->work_seconds = (int64_t)d.work_minutes * 60;
            draft->break_seconds = d.break_seconds;
            draft->snooze_seconds = (int64_t)d.snooze_minutes * 60;
        }
    }

    draft->desk_check = 0;
    for (int i = 0; i < BLINK_DESK_CHECK_COUNT; i++) {
        if (is_checked(onboarding->desk_checks[i])) {
            draft->desk_check |= 1 << i;
        }
    }
    draft->onboarding_done = true;
}

static void on_back_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkOnboarding *onboarding = user_data;
    if (onboarding->step > 0) {
        show_step(onboarding, onboarding->step - 1);
    }
}

static void on_next_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkOnboarding *onboarding = user_data;
    if (onboarding->step < STEP_COUNT - 1) {
        show_step(onboarding, onboarding->step + 1);
        return;
    }

    collect_choices(onboarding);
    /* Clearing the window first keeps on_window_destroy from reporting a skip. */
    GtkWidget *window = onboarding->window;
    onboarding->window = NULL;
    gtk_widget_destroy(window);
    if (onboarding->callbacks.on_finish != NULL) {
        onboarding->callbacks.on_finish(&onboarding->draft,
                                        onboarding->track_water,
                                        onboarding->callbacks.user_data);
    }
}

static void on_skip_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    BlinkOnboarding *onboarding = user_data;
    gtk_widget_destroy(onboarding->window);
}

static gboolean on_key_press(GtkWidget *widget,
                             GdkEventKey *event,
                             gpointer user_data) {
    (void)user_data;
    if (event->keyval == GDK_KEY_Escape) {
        gtk_widget_destroy(widget);
        return TRUE;
    }
    return FALSE;
}

/* Skip, Esc and the window's close button all end up here. */
static void on_window_destroy(GtkWidget *widget, gpointer user_data) {
    (void)widget;
    BlinkOnboarding *onboarding = user_data;
    if (onboarding->window == NULL) {
        return;
    }
    onboarding->window = NULL;
    if (onboarding->callbacks.on_skip != NULL) {
        onboarding->callbacks.on_skip(onboarding->callbacks.user_data);
    }
}

static GtkWidget *new_button(const char *label) {
    GtkWidget *button = gtk_button_new_with_label(label);
    add_class(button, "blink-btn");
    return button;
}

BlinkOnboarding *blink_onboarding_new(const BlinkOnboardingCallbacks *callbacks) {
    BlinkOnboarding *onboarding = calloc(1, sizeof(*onboarding));
    if (onboarding == NULL) {
        return NULL;
    }
    if (callbacks != NULL) {
        onboarding->callbacks = *callbacks;
    }
    return onboarding;
}

void blink_onboarding_show(BlinkOnboarding *onboarding,
                           const BlinkConfig *current, bool tracks_water) {
    if (onboarding == NULL || current == NULL) {
        return;
    }
    if (onboarding->window != NULL) {
        gtk_window_present(GTK_WINDOW(onboarding->window));
        return;
    }
    onboarding->draft = *current;
    onboarding->track_water = tracks_water;

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "Welcome to Blink");
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_position(GTK_WINDOW(win), GTK_WIN_POS_CENTER);
    gtk_container_set_border_width(GTK_CONTAINER(win), 24);
    add_class(win, "blink-dialog");

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 18);
    gtk_widget_set_size_request(root, 400, -1);
    gtk_container_add(GTK_CONTAINER(win), root);

    GtkWidget *header = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    onboarding->progress_label = new_label("", "blink-section-label");
    onboarding->title_label = new_label("", "blink-dialog-title");
    onboarding->subtitle_label = new_label("", "blink-dialog-subtitle");
    gtk_box_pack_start(GTK_BOX(header), onboarding->progress_label, FALSE,
                       FALSE, 0);
    gtk_box_pack_start(GTK_BOX(header), onboarding->title_label, FALSE, FALSE,
                       0);
    gtk_box_pack_start(GTK_BOX(header), onboarding->subtitle_label, FALSE,
                       FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), header, FALSE, FALSE, 0);

    onboarding->stack = gtk_stack_new();
    gtk_box_pack_start(GTK_BOX(root), onboarding->stack, TRUE, TRUE, 0);
    build_care_step(onboarding);
    build_rhythm_step(onboarding);
    build_desk_step(onboarding);

    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *skip_btn =
        new_button(current->onboarding_done ? "Close" : "Skip setup");
    onboarding->back_btn = new_button("Back");
    onboarding->next_btn = new_button("Next");
    add_class(onboarding->next_btn, "blink-btn-primary");
    gtk_box_pack_start(GTK_BOX(buttons), skip_btn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(buttons), onboarding->next_btn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(buttons), onboarding->back_btn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(root), buttons, FALSE, FALSE, 0);

    g_signal_connect(win, "destroy", G_CALLBACK(on_window_destroy), onboarding);
    g_signal_connect(win, "key-press-event", G_CALLBACK(on_key_press), NULL);
    g_signal_connect(skip_btn, "clicked", G_CALLBACK(on_skip_clicked),
                     onboarding);
    g_signal_connect(onboarding->back_btn, "clicked",
                     G_CALLBACK(on_back_clicked), onboarding);
    g_signal_connect(onboarding->next_btn, "clicked",
                     G_CALLBACK(on_next_clicked), onboarding);

    onboarding->window = win;
    gtk_widget_show_all(win);
    show_step(onboarding, 0);
    gtk_widget_grab_focus(onboarding->next_btn);
}

bool blink_onboarding_is_open(const BlinkOnboarding *onboarding) {
    return onboarding != NULL && onboarding->window != NULL;
}

void blink_onboarding_free(BlinkOnboarding *onboarding) {
    if (onboarding == NULL) {
        return;
    }
    /* Quitting Blink is not a skip, so setup is offered again next time. */
    GtkWidget *window = onboarding->window;
    onboarding->window = NULL;
    if (window != NULL) {
        gtk_widget_destroy(window);
    }
    free(onboarding);
}
