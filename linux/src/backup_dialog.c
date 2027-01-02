#include "backup_dialog.h"

#include <string.h>

/* More lines than this would make the preview taller than small screens. */
#define MAX_PREVIEW_LINES 12

/* The native chooser goes through the desktop portal in Flatpak and Snap. */
static GFile *choose_file(GtkWindow *parent, GtkFileChooserAction action) {
    bool saving = action == GTK_FILE_CHOOSER_ACTION_SAVE;
    GtkFileChooserNative *native = gtk_file_chooser_native_new(
        saving ? "Export Backup" : "Import Backup", parent, action,
        saving ? "Export" : "Open", "Cancel");
    GtkFileChooser *chooser = GTK_FILE_CHOOSER(native);

    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "Blink backups (*.json)");
    gtk_file_filter_add_pattern(filter, "*.json");
    gtk_file_chooser_add_filter(chooser, filter);

    if (saving) {
        char date[16];
        blink_date_format(blink_stats_local_today(), date, sizeof(date));
        g_autofree char *name = g_strdup_printf("blink-backup-%s.json", date);
        gtk_file_chooser_set_current_name(chooser, name);
        gtk_file_chooser_set_do_overwrite_confirmation(chooser, TRUE);
    }

    GFile *file = NULL;
    if (gtk_native_dialog_run(GTK_NATIVE_DIALOG(native)) ==
        GTK_RESPONSE_ACCEPT) {
        file = gtk_file_chooser_get_file(chooser);
    }
    g_object_unref(native);
    return file;
}

void blink_backup_dialog_message(GtkWindow *parent,
                                 GtkMessageType type,
                                 const char *title,
                                 const char *detail) {
    GtkWidget *dialog = gtk_message_dialog_new(
        parent, GTK_DIALOG_MODAL, type, GTK_BUTTONS_CLOSE, "%s", title);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s",
                                             detail);
    (void)gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
}

void blink_backup_dialog_export(GtkWindow *parent, const char *json) {
    g_autoptr(GFile) file = choose_file(parent, GTK_FILE_CHOOSER_ACTION_SAVE);
    if (file == NULL) {
        return;
    }

    g_autoptr(GError) error = NULL;
    if (!g_file_replace_contents(file, json, strlen(json), NULL, FALSE,
                                 G_FILE_CREATE_PRIVATE, NULL, NULL, &error)) {
        blink_backup_dialog_message(parent, GTK_MESSAGE_ERROR,
                                    "Could not save the backup",
                                    error->message);
    }
}

char *blink_backup_dialog_open(GtkWindow *parent, gsize *length) {
    g_autoptr(GFile) file = choose_file(parent, GTK_FILE_CHOOSER_ACTION_OPEN);
    if (file == NULL) {
        return NULL;
    }

    /* One byte over the limit is enough for the size check to reject it. */
    const gsize capacity = BLINK_BACKUP_MAX_BYTES + 1;
    g_autoptr(GError) error = NULL;
    g_autoptr(GFileInputStream) stream = g_file_read(file, NULL, &error);
    g_autofree char *data = g_malloc(capacity);
    if (stream == NULL ||
        !g_input_stream_read_all(G_INPUT_STREAM(stream), data, capacity, length,
                                 NULL, &error)) {
        blink_backup_dialog_message(parent, GTK_MESSAGE_ERROR,
                                    "Could not open the backup",
                                    error->message);
        return NULL;
    }
    return g_steal_pointer(&data);
}

static char *describe_plan(const BlinkBackupPlan *plan) {
    GString *text = g_string_new(NULL);
    guint changes = plan->setting_changes->len;
    if (changes == 0) {
        g_string_append(text, "Settings: no changes\n");
    } else {
        g_string_append(text, "Settings that will change:\n");
        guint shown = changes > MAX_PREVIEW_LINES ? MAX_PREVIEW_LINES - 1
                                                  : changes;
        for (guint i = 0; i < shown; i++) {
            g_string_append_printf(
                text, "  • %s\n",
                (const char *)g_ptr_array_index(plan->setting_changes, i));
        }
        if (shown < changes) {
            g_string_append_printf(text, "  • and %u more\n", changes - shown);
        }
    }
    if (plan->settings_skipped > 0) {
        g_string_append_printf(
            text, "Settings outside Blink's limits, left as they are: %d\n",
            plan->settings_skipped);
    }
    g_string_append_printf(
        text, "\nDays of stats in the backup: %d\n  • New: %d\n  • Updated: %d\n",
        plan->days_in_file, plan->days_added, plan->days_updated);
    g_string_append(text,
                    "\nYour recorded breaks are kept. If a day is in both "
                    "places, the higher numbers are used.");
    return g_string_free(text, FALSE);
}

bool blink_backup_dialog_confirm(GtkWindow *parent,
                                 const BlinkBackupPlan *plan) {
    g_autofree char *detail = describe_plan(plan);
    GtkWidget *dialog = gtk_message_dialog_new(
        parent, GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
        "Import this backup?");
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s",
                                             detail);
    gtk_dialog_add_button(GTK_DIALOG(dialog), "Cancel", GTK_RESPONSE_CANCEL);
    gtk_dialog_add_button(GTK_DIALOG(dialog), "Import", GTK_RESPONSE_ACCEPT);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
    bool accepted = gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT;
    gtk_widget_destroy(dialog);
    return accepted;
}
