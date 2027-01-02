#ifndef BLINK_BACKUP_DIALOG_H
#define BLINK_BACKUP_DIALOG_H

#include "backup.h"

#include <gtk/gtk.h>
#include <stdbool.h>

/* Asks where to save, writes the file, and reports any error. */
void blink_backup_dialog_export(GtkWindow *parent, const char *json);

/* Asks for a file and reads it. Returns NULL if canceled or unreadable. */
char *blink_backup_dialog_open(GtkWindow *parent, gsize *length);

/* Shows what would change. Returns true only if the person chooses Import. */
bool blink_backup_dialog_confirm(GtkWindow *parent,
                                 const BlinkBackupPlan *plan);

void blink_backup_dialog_message(GtkWindow *parent,
                                 GtkMessageType type,
                                 const char *title,
                                 const char *detail);

#endif /* BLINK_BACKUP_DIALOG_H */
