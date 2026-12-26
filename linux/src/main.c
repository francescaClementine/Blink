#include "activity.h"
#include "config.h"
#include "display_backend.h"
#include "overlay.h"
#include "settings.h"
#include "stats.h"
#include "stats_window.h"
#include "timer.h"
#include "tray.h"

#include <canberra.h>
#include <gio/gio.h>
#include <glib-unix.h>
#include <gtk/gtk.h>
#include <stdbool.h>
#include <stdint.h>

#define BLINK_APP_ID "io.github.francescaclementine.blink"

typedef struct {
    GtkApplication *gtk_app;
    BlinkConfig config;
    BlinkStats stats;
    BlinkTimer timer;
    BlinkActivity *activity;
    BlinkOverlay *overlay;
    BlinkSettings *settings;
    BlinkStatsWindow *stats_window;
    BlinkTray *tray;
    ca_context *sound_ctx;
    GCancellable *dbus_cancellable;
    GDBusConnection *system_bus;
    GDBusConnection *session_bus;
    guint sleep_sub_id;
    guint lock_sub_ids[3];
    uint32_t stretch_notif_id;
    int64_t sleep_start_boot_ms;
    int64_t last_active_mono_ms;
    int64_t last_stats_save_mono_ms;
    bool has_active_sample;
    bool stats_dirty;
    bool sleep_tracking;
    uint64_t break_prompt_index;
    int64_t last_idle_ms;
    bool initialized;
    bool holding;
    gint cli_work_seconds;
    gint cli_break_seconds;
    gint cli_snooze_seconds;
    gint cli_idle_pause_seconds;
    gint cli_idle_reset_seconds;
    guint timer_source_id;
    guint sigint_id;
    guint sigterm_id;
} BlinkApp;

static void cancel_timer_source(BlinkApp *app) {
    if (app->timer_source_id != 0) {
        g_source_remove(app->timer_source_id);
        app->timer_source_id = 0;
    }
}

static double compute_progress(const BlinkTimer *timer, int64_t now_ms) {
    int64_t total_ms = blink_timer_total_ms(timer);
    int64_t rem_ms = blink_timer_remaining_ms(timer, now_ms);
    if (total_ms <= 0) {
        return 0.0;
    }
    double frac = (double)rem_ms / (double)total_ms;
    if (frac < 0.0) {
        return 0.0;
    }
    if (frac > 1.0) {
        return 1.0;
    }
    return frac;
}

static void schedule_timer(BlinkApp *app);

static void update_tray(BlinkApp *app, int64_t now_ms) {
    blink_tray_update(app->tray, blink_timer_state(&app->timer),
                      blink_timer_pause_reasons(&app->timer),
                      blink_timer_is_break_deferred(&app->timer),
                      blink_timer_remaining_seconds(&app->timer, now_ms),
                      blink_timer_pause_remaining_seconds(&app->timer, now_ms));
}

static void close_warning_notification(BlinkApp *app) {
    blink_overlay_hide_warning(app->overlay);
}

static void send_warning_notification(BlinkApp *app, int64_t remaining_s) {
    blink_overlay_show_warning(app->overlay, remaining_s);
}

static void destroy_sound_ctx(BlinkApp *app) {
    if (app->sound_ctx != NULL) {
        ca_context_destroy(app->sound_ctx);
        app->sound_ctx = NULL;
    }
}

static void play_break_sound(BlinkApp *app) {
    if (!app->config.sound_enabled) {
        return;
    }

    if (app->sound_ctx == NULL) {
        if (ca_context_create(&app->sound_ctx) == CA_SUCCESS) {
            (void)ca_context_change_props(app->sound_ctx,
                                          CA_PROP_APPLICATION_NAME, "Blink",
                                          NULL);
        } else {
            app->sound_ctx = NULL;
        }
    }

    if (app->sound_ctx != NULL) {
        int rc = ca_context_play(app->sound_ctx, 0, CA_PROP_EVENT_ID,
                                 "complete", CA_PROP_EVENT_DESCRIPTION,
                                 "Eye break started", NULL);
        if (rc == CA_SUCCESS) {
            return;
        }
        rc = ca_context_play(app->sound_ctx, 0, CA_PROP_EVENT_ID, "bell",
                             CA_PROP_EVENT_DESCRIPTION, "Eye break started",
                             NULL);
        if (rc == CA_SUCCESS) {
            return;
        }
    }

    GdkDisplay *display = gdk_display_get_default();
    if (display != NULL) {
        gdk_display_beep(display);
    }
}

static void save_stats_now(BlinkApp *app, int64_t now_ms) {
    if (app->stats.days == NULL) {
        return;
    }
    if (blink_stats_save(&app->stats, NULL)) {
        app->stats_dirty = false;
        app->last_stats_save_mono_ms = now_ms;
    }
}

static bool is_active_screen_state(BlinkTimerState state) {
    return state == BLINK_TIMER_WORK || state == BLINK_TIMER_SNOOZED;
}

static void rollover_stats_if_needed(BlinkApp *app, int64_t now_ms) {
    if (blink_stats_rollover(&app->stats, blink_stats_local_today())) {
        app->has_active_sample = false;
        if (app->stats_dirty) {
            save_stats_now(app, now_ms);
        }
    }
}

static void on_stretch_notify_done(GObject *source,
                                   GAsyncResult *res,
                                   gpointer user_data) {
    BlinkApp *app = user_data;
    GError *error = NULL;
    GVariant *result = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source),
                                                     res, &error);
    if (result == NULL) {
        if (error != NULL) {
            g_error_free(error);
        }
        return;
    }

    if (g_variant_is_of_type(result, G_VARIANT_TYPE("(u)"))) {
        guint32 id = 0;
        g_variant_get(result, "(u)", &id);
        app->stretch_notif_id = (uint32_t)id;
    }
    g_variant_unref(result);
}

static void send_stretch_notification(BlinkApp *app) {
    if (app->session_bus == NULL) {
        return;
    }

    GVariantBuilder actions_builder;
    g_variant_builder_init(&actions_builder, G_VARIANT_TYPE("as"));

    GVariantBuilder hints_builder;
    g_variant_builder_init(&hints_builder, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&hints_builder, "{sv}", "urgency",
                          g_variant_new_byte(1));

    g_dbus_connection_call(
        app->session_bus, "org.freedesktop.Notifications",
        "/org/freedesktop/Notifications", "org.freedesktop.Notifications",
        "Notify",
        g_variant_new("(susssasa{sv}i)", "Blink",
                      (guint32)app->stretch_notif_id, "xsi-eye-symbolic",
                      "Time to stand up and stretch",
                      "You have been active for 60 minutes. Roll your "
                      "shoulders and walk around briefly.",
                      &actions_builder, &hints_builder, 10000),
        G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, 1000,
        app->dbus_cancellable, on_stretch_notify_done, app);
}

static void account_active_time(BlinkApp *app, int64_t now_ms) {
    rollover_stats_if_needed(app, now_ms);

    bool active = is_active_screen_state(blink_timer_state(&app->timer));
    if (active && app->has_active_sample && now_ms > app->last_active_mono_ms) {
        int64_t delta_ms = now_ms - app->last_active_mono_ms;
        if (delta_ms > 0 && delta_ms <= 15000) {
            blink_stats_add_active_ms(&app->stats, delta_ms);
            app->stats_dirty = true;
            if (blink_timer_consume_stretch_reminder(&app->timer, delta_ms)) {
                send_stretch_notification(app);
            }
        }
    }

    app->last_active_mono_ms = now_ms;
    app->has_active_sample = active;

    if (app->stats_dirty &&
        now_ms - app->last_stats_save_mono_ms >= 60000) {
        save_stats_now(app, now_ms);
    }
}

static void handle_timer_event(BlinkApp *app,
                               BlinkTimerEvent event,
                               int64_t now_ms) {
    rollover_stats_if_needed(app, now_ms);

    switch (event) {
    case BLINK_TIMER_EVENT_BREAK_STARTED:
        app->has_active_sample = false;
        close_warning_notification(app);
        play_break_sound(app);
        blink_overlay_set_cue_text(
            app->overlay,
            blink_timer_break_prompt(app->config.rotating_prompts,
                                     app->break_prompt_index));
        if (app->config.rotating_prompts) {
            app->break_prompt_index++;
        }
        blink_overlay_set_cycle_timing(app->overlay, app->timer.deadline_ms,
                                       blink_timer_total_ms(&app->timer));
        blink_overlay_show(app->overlay,
                           blink_timer_remaining_seconds(&app->timer, now_ms),
                           compute_progress(&app->timer, now_ms));
        break;
    case BLINK_TIMER_EVENT_BREAK_FINISHED:
        blink_overlay_hide(app->overlay);
        blink_stats_record_completed(&app->stats);
        save_stats_now(app, now_ms);
        app->last_active_mono_ms = now_ms;
        app->has_active_sample = true;
        break;
    case BLINK_TIMER_EVENT_BREAK_SKIPPED:
        blink_overlay_hide(app->overlay);
        blink_stats_record_skipped(&app->stats);
        save_stats_now(app, now_ms);
        app->last_active_mono_ms = now_ms;
        app->has_active_sample = true;
        break;
    case BLINK_TIMER_EVENT_BREAK_SNOOZED:
        blink_overlay_hide(app->overlay);
        blink_stats_record_snoozed(&app->stats);
        save_stats_now(app, now_ms);
        app->last_active_mono_ms = now_ms;
        app->has_active_sample = true;
        break;
    case BLINK_TIMER_EVENT_PAUSED:
    case BLINK_TIMER_EVENT_RESET:
        app->has_active_sample = false;
        close_warning_notification(app);
        if (blink_overlay_is_visible(app->overlay)) {
            blink_overlay_hide(app->overlay);
        }
        break;
    case BLINK_TIMER_EVENT_RESUMED:
        app->last_active_mono_ms = now_ms;
        app->has_active_sample =
            is_active_screen_state(blink_timer_state(&app->timer));
        break;
    case BLINK_TIMER_EVENT_NONE:
    default:
        break;
    }

    update_tray(app, now_ms);
}

static void on_overlay_skip(void *user_data) {
    BlinkApp *app = user_data;
    int64_t now_ms = blink_timer_monotonic_ms();
    BlinkTimerEvent event = blink_timer_skip(&app->timer, now_ms);
    handle_timer_event(app, event, now_ms);
    schedule_timer(app);
}

static void on_overlay_snooze(void *user_data) {
    BlinkApp *app = user_data;
    int64_t now_ms = blink_timer_monotonic_ms();
    BlinkTimerEvent event = blink_timer_snooze(&app->timer, now_ms);
    handle_timer_event(app, event, now_ms);
    schedule_timer(app);
}

static void on_tray_toggle_pause(void *user_data) {
    BlinkApp *app = user_data;
    int64_t now_ms = blink_timer_monotonic_ms();
    BlinkTimerEvent event = blink_timer_is_manually_paused(&app->timer)
                                ? blink_timer_resume(&app->timer, now_ms)
                                : blink_timer_pause(&app->timer, now_ms);
    handle_timer_event(app, event, now_ms);
    schedule_timer(app);
}

static void on_tray_pause_for(int64_t seconds, void *user_data) {
    BlinkApp *app = user_data;
    int64_t now_ms = blink_timer_monotonic_ms();
    BlinkTimerEvent event =
        blink_timer_pause_for(&app->timer, seconds * 1000, now_ms);
    handle_timer_event(app, event, now_ms);
    schedule_timer(app);
}

static void on_tray_break_now(void *user_data) {
    BlinkApp *app = user_data;
    int64_t now_ms = blink_timer_monotonic_ms();
    BlinkTimerEvent event = blink_timer_break_now(&app->timer, now_ms);
    handle_timer_event(app, event, now_ms);
    schedule_timer(app);
}

static void on_tray_stats(void *user_data) {
    BlinkApp *app = user_data;
    rollover_stats_if_needed(app, blink_timer_monotonic_ms());
    blink_stats_window_show(app->stats_window, &app->stats);
}

static void on_tray_settings(void *user_data) {
    BlinkApp *app = user_data;
    blink_settings_show(app->settings, &app->config);
}

static void on_settings_save(const BlinkConfig *config, void *user_data) {
    BlinkApp *app = user_data;
    app->config = *config;
    (void)blink_config_save(&app->config, NULL);

    int64_t now_ms = blink_timer_monotonic_ms();
    BlinkTimerConfig timer_cfg;
    if (blink_timer_config_from_seconds(&timer_cfg, app->config.work_seconds,
                                        app->config.break_seconds,
                                        app->config.snooze_seconds)) {
        (void)blink_timer_apply_config(&app->timer, &timer_cfg, now_ms);
    }
    blink_overlay_set_durations(app->overlay, app->config.work_seconds,
                                app->config.break_seconds);
    blink_overlay_set_snooze_seconds(app->overlay, app->config.snooze_seconds);
    blink_overlay_set_strict_mode(app->overlay, app->config.strict_mode);
    blink_timer_set_stretch_enabled(&app->timer,
                                    app->config.stretch_reminder_enabled);
    (void)blink_autostart_set_enabled(app->config.start_on_login, NULL, NULL);
    if (!app->config.sound_enabled) {
        destroy_sound_ctx(app);
    }
    update_tray(app, now_ms);
    schedule_timer(app);
}

static void on_tray_quit(void *user_data) {
    BlinkApp *app = user_data;
    g_application_quit(G_APPLICATION(app->gtk_app));
}

static gboolean on_timer_tick(gpointer user_data) {
    BlinkApp *app = user_data;
    app->timer_source_id = 0;

    int64_t now_ms = blink_timer_monotonic_ms();
    int64_t boot_now_ms = blink_timer_boottime_ms();
    BlinkTimerEvent suspend_event =
        blink_timer_check_suspend(&app->timer, now_ms, boot_now_ms);
    if (suspend_event != BLINK_TIMER_EVENT_NONE) {
        app->has_active_sample = false;
        handle_timer_event(app, suspend_event, now_ms);
        schedule_timer(app);
        return G_SOURCE_REMOVE;
    }

    account_active_time(app, now_ms);

    if (blink_timer_is_manually_paused(&app->timer)) {
        BlinkTimerEvent event = blink_timer_tick(&app->timer, now_ms);
        handle_timer_event(app, event, now_ms);
        schedule_timer(app);
        return G_SOURCE_REMOVE;
    }

    bool fullscreen = blink_activity_is_fullscreen(app->activity);
    BlinkTimerEvent fs_event =
        blink_timer_set_fullscreen(&app->timer, fullscreen, now_ms);
    handle_timer_event(app, fs_event, now_ms);

    int64_t idle_ms = 0;
    if (!fullscreen && blink_activity_get_idle_ms(app->activity, &idle_ms)) {
        app->last_idle_ms = idle_ms;
        BlinkTimerEvent idle_event =
            blink_timer_update_idle(&app->timer, idle_ms, now_ms);
        handle_timer_event(app, idle_event, now_ms);
    } else if (fullscreen) {
        /* No input while the active window is fullscreen is not away. */
        app->last_idle_ms = 0;
        BlinkTimerEvent idle_event =
            blink_timer_update_idle(&app->timer, 0, now_ms);
        handle_timer_event(app, idle_event, now_ms);
    }

    BlinkTimerEvent event = blink_timer_tick(&app->timer, now_ms);
    handle_timer_event(app, event, now_ms);

    if (event == BLINK_TIMER_EVENT_NONE &&
        blink_timer_state(&app->timer) == BLINK_TIMER_BREAK) {
        if (blink_timer_movement_break_active(&app->timer)) { char movement_text[512]; snprintf(movement_text, sizeof(movement_text), "%s %s", blink_timer_movement_cue(&app->timer, now_ms), blink_timer_movement_safety_text()); blink_overlay_set_cue_text(app->overlay, movement_text); }
        blink_overlay_update(app->overlay,
                             blink_timer_remaining_seconds(&app->timer, now_ms),
                             compute_progress(&app->timer, now_ms));
    } else if (blink_timer_consume_warning(&app->timer, now_ms) ||
               blink_overlay_is_warning_visible(app->overlay)) {
        if (fullscreen || blink_timer_is_paused(&app->timer) ||
            blink_timer_state(&app->timer) == BLINK_TIMER_BREAK) {
            close_warning_notification(app);
        } else {
            send_warning_notification(
                app, blink_timer_remaining_seconds(&app->timer, now_ms));
        }
    }

    schedule_timer(app);
    return G_SOURCE_REMOVE;
}

static void schedule_timer(BlinkApp *app) {
    cancel_timer_source(app);

    int64_t now_ms = blink_timer_monotonic_ms();
    int64_t delay_ms = blink_timer_next_wakeup_ms(&app->timer, now_ms);
    if (delay_ms <= 0) {
        if (blink_timer_is_paused(&app->timer)) {
            return;
        }
        delay_ms = 1;
    }
    if (delay_ms > G_MAXUINT) {
        delay_ms = G_MAXUINT;
    }

    if (delay_ms >= 1000 && (delay_ms % 1000) == 0) {
        app->timer_source_id =
            g_timeout_add_seconds((guint)(delay_ms / 1000), on_timer_tick, app);
    } else {
        app->timer_source_id =
            g_timeout_add((guint)delay_ms, on_timer_tick, app);
    }
}

static void on_prepare_for_sleep(GDBusConnection *connection,
                                 const gchar *sender_name,
                                 const gchar *object_path,
                                 const gchar *interface_name,
                                 const gchar *signal_name,
                                 GVariant *parameters,
                                 gpointer user_data) {
    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    BlinkApp *app = user_data;

    if (parameters == NULL ||
        !g_variant_is_of_type(parameters, G_VARIANT_TYPE("(b)"))) {
        return;
    }

    gboolean going_to_sleep = FALSE;
    g_variant_get(parameters, "(b)", &going_to_sleep);

    int64_t boot_now_ms = blink_timer_boottime_ms();
    int64_t mono_now_ms = blink_timer_monotonic_ms();

    if (going_to_sleep) {
        app->sleep_start_boot_ms = boot_now_ms;
        app->sleep_tracking = true;
        return;
    }

    int64_t slept_ms = 0;
    if (app->sleep_tracking && boot_now_ms > app->sleep_start_boot_ms) {
        slept_ms = boot_now_ms - app->sleep_start_boot_ms;
    }
    app->sleep_tracking = false;

    BlinkTimerEvent event =
        blink_timer_handle_suspend(&app->timer, slept_ms, mono_now_ms);
    if (event == BLINK_TIMER_EVENT_NONE) {
        event = blink_timer_check_suspend(&app->timer, mono_now_ms,
                                          boot_now_ms);
    } else {
        app->timer.last_boot_ms = boot_now_ms;
        app->timer.last_boot_mono_ms = mono_now_ms;
        app->timer.has_boot_baseline = true;
    }
    handle_timer_event(app, event, mono_now_ms);
    schedule_timer(app);
}

static void apply_screen_lock(BlinkApp *app, bool locked) {
    int64_t mono_now_ms = blink_timer_monotonic_ms();
    int64_t boot_now_ms = blink_timer_boottime_ms();
    BlinkTimerEvent event =
        blink_timer_set_locked(&app->timer, locked, mono_now_ms, boot_now_ms);
    if (!locked) {
        app->timer.last_boot_ms = boot_now_ms;
        app->timer.last_boot_mono_ms = mono_now_ms;
        app->timer.has_boot_baseline = true;
    }
    handle_timer_event(app, event, mono_now_ms);
    update_tray(app, mono_now_ms);
    schedule_timer(app);
}

static void on_screensaver_active_changed(GDBusConnection *connection,
                                          const gchar *sender_name,
                                          const gchar *object_path,
                                          const gchar *interface_name,
                                          const gchar *signal_name,
                                          GVariant *parameters,
                                          gpointer user_data) {
    (void)connection;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;
    BlinkApp *app = user_data;

    if (parameters == NULL ||
        !g_variant_is_of_type(parameters, G_VARIANT_TYPE("(b)"))) {
        return;
    }

    gboolean active = FALSE;
    g_variant_get(parameters, "(b)", &active);
    apply_screen_lock(app, active != FALSE);
}

static void on_xfce_get_active_done(GObject *source,
                                    GAsyncResult *res,
                                    gpointer user_data) {
    BlinkApp *app = user_data;
    GError *error = NULL;
    GVariant *result = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source),
                                                     res, &error);
    if (result == NULL) {
        if (error != NULL) {
            g_error_free(error);
        }
        return;
    }

    if (g_variant_is_of_type(result, G_VARIANT_TYPE("(b)"))) {
        gboolean active = FALSE;
        g_variant_get(result, "(b)", &active);
        if (active) {
            apply_screen_lock(app, true);
        }
    }
    g_variant_unref(result);
}

static void on_session_bus_ready(GObject *source,
                                 GAsyncResult *res,
                                 gpointer user_data) {
    (void)source;
    BlinkApp *app = user_data;
    GError *error = NULL;
    GDBusConnection *bus = g_bus_get_finish(res, &error);
    if (bus == NULL) {
        if (error != NULL) {
            g_error_free(error);
        }
        return;
    }

    static const char *const lock_ifaces[3] = {
        "org.xfce.ScreenSaver",
        "org.freedesktop.ScreenSaver",
        "org.gnome.ScreenSaver",
    };

    app->session_bus = bus;
    for (size_t i = 0; i < 3; i++) {
        app->lock_sub_ids[i] = g_dbus_connection_signal_subscribe(
            bus, NULL, lock_ifaces[i], "ActiveChanged", NULL, NULL,
            G_DBUS_SIGNAL_FLAGS_NONE, on_screensaver_active_changed, app, NULL);
    }

    g_dbus_connection_call(bus, "org.xfce.ScreenSaver", "/org/xfce/ScreenSaver",
                           "org.xfce.ScreenSaver", "GetActive", NULL,
                           G_VARIANT_TYPE("(b)"),
                           G_DBUS_CALL_FLAGS_NO_AUTO_START, 1000,
                           app->dbus_cancellable, on_xfce_get_active_done, app);
}

static void on_system_bus_ready(GObject *source,
                                GAsyncResult *res,
                                gpointer user_data) {
    (void)source;
    BlinkApp *app = user_data;
    GError *error = NULL;
    GDBusConnection *bus = g_bus_get_finish(res, &error);
    if (bus == NULL) {
        if (error != NULL) {
            g_error_free(error);
        }
        return;
    }

    app->system_bus = bus;
    app->sleep_sub_id = g_dbus_connection_signal_subscribe(
        bus, "org.freedesktop.login1", "org.freedesktop.login1.Manager",
        "PrepareForSleep", "/org/freedesktop/login1", NULL,
        G_DBUS_SIGNAL_FLAGS_NONE, on_prepare_for_sleep, app, NULL);
}

static gboolean on_sigint(gpointer user_data) {
    BlinkApp *app = user_data;
    app->sigint_id = 0;
    g_application_quit(G_APPLICATION(app->gtk_app));
    return G_SOURCE_REMOVE;
}

static gboolean on_sigterm(gpointer user_data) {
    BlinkApp *app = user_data;
    app->sigterm_id = 0;
    g_application_quit(G_APPLICATION(app->gtk_app));
    return G_SOURCE_REMOVE;
}

static gint on_handle_local_options(GApplication *gapp,
                                    GVariantDict *options,
                                    gpointer user_data) {
    (void)gapp;
    (void)options;
    BlinkApp *app = user_data;

    if ((app->cli_work_seconds != -1 && app->cli_work_seconds < 1) ||
        (app->cli_break_seconds != -1 && app->cli_break_seconds < 1) ||
        (app->cli_snooze_seconds != -1 && app->cli_snooze_seconds < 1) ||
        (app->cli_idle_pause_seconds != -1 &&
         app->cli_idle_pause_seconds < 1) ||
        (app->cli_idle_reset_seconds != -1 &&
         app->cli_idle_reset_seconds < 1)) {
        g_printerr("blink: interval options must be positive integers (>= 1)\n");
        return 1;
    }

    if (app->cli_idle_pause_seconds != -1 &&
        app->cli_idle_reset_seconds != -1 &&
        app->cli_idle_reset_seconds < app->cli_idle_pause_seconds) {
        g_printerr(
            "blink: idle-reset-seconds must be >= idle-pause-seconds\n");
        return 1;
    }

    return -1;
}

static void on_activate(GApplication *gapp, gpointer user_data) {
    BlinkApp *app = user_data;

    if (app->initialized) {
        return;
    }

    (void)blink_config_load(&app->config, NULL);
    blink_stats_init(&app->stats, blink_stats_local_today());
    (void)blink_stats_load(&app->stats, NULL);

    int64_t work_s = app->cli_work_seconds > 0 ? app->cli_work_seconds
                                               : app->config.work_seconds;
    int64_t break_s = app->cli_break_seconds > 0 ? app->cli_break_seconds
                                                 : app->config.break_seconds;
    int64_t snooze_s = app->cli_snooze_seconds > 0 ? app->cli_snooze_seconds
                                                   : app->config.snooze_seconds;
    int64_t idle_pause_s = app->cli_idle_pause_seconds > 0
                               ? app->cli_idle_pause_seconds
                               : app->config.idle_pause_seconds;
    int64_t idle_reset_s = app->cli_idle_reset_seconds > 0
                               ? app->cli_idle_reset_seconds
                               : app->config.idle_reset_seconds;
    if (idle_reset_s < idle_pause_s) {
        idle_reset_s = idle_pause_s;
    }

    BlinkTimerConfig cfg;
    if (!blink_timer_config_from_seconds(&cfg, work_s, break_s, snooze_s) ||
        !blink_timer_init(&app->timer, &cfg, blink_timer_monotonic_ms()) ||
        !blink_timer_set_idle_thresholds_ms(&app->timer, idle_pause_s * 1000,
                                            idle_reset_s * 1000)) {
        g_printerr("blink: failed to initialize timer\n");
        g_application_quit(gapp);
        return;
    }
    blink_timer_set_stretch_enabled(&app->timer,
                                    app->config.stretch_reminder_enabled);

    BlinkDisplayBackend backend = blink_display_backend_current();
    g_message("display backend: %s; layer shell: %s",
              blink_display_backend_name(backend),
              blink_wayland_layer_shell_supported() ? "available"
                                                    : "unavailable");
    if (backend == BLINK_DISPLAY_BACKEND_WAYLAND &&
        !blink_wayland_layer_shell_supported()) {
        g_warning("Wayland compositor does not provide layer shell; "
                  "using regular fullscreen windows");
    }
    app->activity = blink_activity_new();
    if (app->activity == NULL) {
        g_printerr("blink: failed to initialize activity monitor\n");
        g_application_quit(gapp);
        return;
    }

    const BlinkOverlayCallbacks overlay_cbs = {
        .on_skip = on_overlay_skip,
        .on_snooze = on_overlay_snooze,
        .user_data = app,
    };
    app->overlay = blink_overlay_new(&overlay_cbs, snooze_s);
    if (app->overlay == NULL) {
        g_printerr("blink: failed to initialize overlay\n");
        blink_activity_free(app->activity);
        app->activity = NULL;
        g_application_quit(gapp);
        return;
    }
    blink_overlay_set_durations(app->overlay, work_s, break_s);
    blink_overlay_set_strict_mode(app->overlay, app->config.strict_mode);

    const BlinkSettingsCallbacks settings_cbs = {
        .on_save = on_settings_save,
        .user_data = app,
    };
    app->settings = blink_settings_new(&settings_cbs);
    if (app->settings == NULL) {
        g_printerr("blink: failed to initialize settings\n");
        blink_overlay_free(app->overlay);
        app->overlay = NULL;
        blink_activity_free(app->activity);
        app->activity = NULL;
        g_application_quit(gapp);
        return;
    }

    app->stats_window = blink_stats_window_new();
    if (app->stats_window == NULL) {
        g_printerr("blink: failed to initialize stats window\n");
        blink_settings_free(app->settings);
        app->settings = NULL;
        blink_overlay_free(app->overlay);
        app->overlay = NULL;
        blink_activity_free(app->activity);
        app->activity = NULL;
        g_application_quit(gapp);
        return;
    }

    const BlinkTrayCallbacks tray_cbs = {
        .on_toggle_pause = on_tray_toggle_pause,
        .on_pause_for = on_tray_pause_for,
        .on_break_now = on_tray_break_now,
        .on_stats = on_tray_stats,
        .on_settings = on_tray_settings,
        .on_quit = on_tray_quit,
        .user_data = app,
    };
    app->tray = blink_tray_new(&tray_cbs);
    if (app->tray == NULL) {
        g_printerr("blink: failed to initialize tray icon\n");
        blink_stats_window_free(app->stats_window);
        app->stats_window = NULL;
        blink_settings_free(app->settings);
        app->settings = NULL;
        blink_overlay_free(app->overlay);
        app->overlay = NULL;
        blink_activity_free(app->activity);
        app->activity = NULL;
        g_application_quit(gapp);
        return;
    }

    app->initialized = true;
    g_application_hold(gapp);
    app->holding = true;

    app->sigint_id = g_unix_signal_add(SIGINT, on_sigint, app);
    app->sigterm_id = g_unix_signal_add(SIGTERM, on_sigterm, app);

    app->dbus_cancellable = g_cancellable_new();
    g_bus_get(G_BUS_TYPE_SYSTEM, app->dbus_cancellable, on_system_bus_ready,
              app);
    g_bus_get(G_BUS_TYPE_SESSION, app->dbus_cancellable, on_session_bus_ready,
              app);

    int64_t init_now = blink_timer_monotonic_ms();
    app->last_active_mono_ms = init_now;
    app->last_stats_save_mono_ms = init_now;
    app->has_active_sample =
        is_active_screen_state(blink_timer_state(&app->timer));
    (void)blink_timer_check_suspend(&app->timer, init_now,
                                    blink_timer_boottime_ms());
    update_tray(app, init_now);
    schedule_timer(app);
}

static void on_shutdown(GApplication *gapp, gpointer user_data) {
    BlinkApp *app = user_data;

    cancel_timer_source(app);
    close_warning_notification(app);
    destroy_sound_ctx(app);
    if (app->dbus_cancellable != NULL) {
        g_cancellable_cancel(app->dbus_cancellable);
        g_object_unref(app->dbus_cancellable);
        app->dbus_cancellable = NULL;
    }
    if (app->session_bus != NULL) {
        for (size_t i = 0; i < 3; i++) {
            if (app->lock_sub_ids[i] != 0) {
                g_dbus_connection_signal_unsubscribe(app->session_bus,
                                                     app->lock_sub_ids[i]);
                app->lock_sub_ids[i] = 0;
            }
        }
        g_object_unref(app->session_bus);
        app->session_bus = NULL;
    }
    if (app->system_bus != NULL) {
        if (app->sleep_sub_id != 0) {
            g_dbus_connection_signal_unsubscribe(app->system_bus,
                                                 app->sleep_sub_id);
            app->sleep_sub_id = 0;
        }
        g_object_unref(app->system_bus);
        app->system_bus = NULL;
    }
    blink_tray_free(app->tray);
    app->tray = NULL;
    blink_stats_window_free(app->stats_window);
    app->stats_window = NULL;
    blink_settings_free(app->settings);
    app->settings = NULL;
    blink_overlay_free(app->overlay);
    app->overlay = NULL;
    blink_activity_free(app->activity);
    app->activity = NULL;
    if (app->stats.days != NULL) {
        if (app->stats_dirty) {
            save_stats_now(app, blink_timer_monotonic_ms());
        }
        blink_stats_clear(&app->stats);
    }

    if (app->sigint_id != 0) {
        g_source_remove(app->sigint_id);
        app->sigint_id = 0;
    }
    if (app->sigterm_id != 0) {
        g_source_remove(app->sigterm_id);
        app->sigterm_id = 0;
    }
    if (app->holding) {
        g_application_release(gapp);
        app->holding = false;
    }
}

int main(int argc, char **argv) {
    BlinkApp app = {
        .cli_work_seconds = -1,
        .cli_break_seconds = -1,
        .cli_snooze_seconds = -1,
        .cli_idle_pause_seconds = -1,
        .cli_idle_reset_seconds = -1,
    };
    blink_config_set_defaults(&app.config);

    const GOptionEntry entries[] = {
        {"work-seconds", 'w', 0, G_OPTION_ARG_INT, &app.cli_work_seconds,
         "Work interval in seconds (default: 1200)", "SEC"},
        {"break-seconds", 'b', 0, G_OPTION_ARG_INT, &app.cli_break_seconds,
         "Break duration in seconds (default: 20)", "SEC"},
        {"snooze-seconds", 's', 0, G_OPTION_ARG_INT, &app.cli_snooze_seconds,
         "Snooze duration in seconds (default: 300)", "SEC"},
        {"idle-pause-seconds", 0, 0, G_OPTION_ARG_INT,
         &app.cli_idle_pause_seconds,
         "Idle time before auto-pausing in seconds (default: 120)", "SEC"},
        {"idle-reset-seconds", 0, 0, G_OPTION_ARG_INT,
         &app.cli_idle_reset_seconds,
         "Idle time before resetting work cycle in seconds (default: 300)",
         "SEC"},
        {NULL},
    };

#if GLIB_CHECK_VERSION(2, 74, 0)
    app.gtk_app = gtk_application_new(BLINK_APP_ID, G_APPLICATION_DEFAULT_FLAGS);
#else
    app.gtk_app = gtk_application_new(BLINK_APP_ID, G_APPLICATION_FLAGS_NONE);
#endif
    g_application_add_main_option_entries(G_APPLICATION(app.gtk_app), entries);

    g_signal_connect(app.gtk_app, "handle-local-options",
                     G_CALLBACK(on_handle_local_options), &app);
    g_signal_connect(app.gtk_app, "activate", G_CALLBACK(on_activate), &app);
    g_signal_connect(app.gtk_app, "shutdown", G_CALLBACK(on_shutdown), &app);

    int status = g_application_run(G_APPLICATION(app.gtk_app), argc, argv);
    g_object_unref(app.gtk_app);
    return status;
}
