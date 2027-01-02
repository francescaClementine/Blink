#ifndef BLINK_BACKUP_H
#define BLINK_BACKUP_H

#include "config.h"
#include "stats.h"

#include <glib.h>
#include <stdbool.h>

/* The file format is described in docs/backup-format.md. */
#define BLINK_BACKUP_SCHEMA_VERSION 1
#define BLINK_BACKUP_MAX_BYTES (2 * 1024 * 1024)

typedef struct {
    BlinkConfig config;
    bool water_enabled;
    int water_goal_ml;
} BlinkBackupSettings;

/* What an import would change. Nothing is applied until the caller does so. */
typedef struct {
    BlinkBackupSettings settings;
    BlinkStats stats;
    GPtrArray *setting_changes; /* Lines such as "Work interval: 20 min → 25 min". */
    int settings_skipped;       /* Values this app does not support. */
    int days_in_file;
    int days_added;
    int days_updated;
} BlinkBackupPlan;

typedef enum {
    BLINK_BACKUP_ERROR_TOO_LARGE,
    BLINK_BACKUP_ERROR_INVALID,
    BLINK_BACKUP_ERROR_NEWER_VERSION,
} BlinkBackupError;

#define BLINK_BACKUP_ERROR (blink_backup_error_quark())
GQuark blink_backup_error_quark(void);

char *blink_backup_serialize(const BlinkBackupSettings *settings,
                             const BlinkStats *stats);

/* Validates the whole file before filling in the plan. The current settings and
 * stats are never modified. On failure the plan is left empty. */
bool blink_backup_plan(BlinkBackupPlan *plan,
                       const char *data,
                       gsize length,
                       const BlinkBackupSettings *current,
                       const BlinkStats *stats,
                       GError **error);
bool blink_backup_plan_has_changes(const BlinkBackupPlan *plan);
void blink_backup_plan_clear(BlinkBackupPlan *plan);

#endif /* BLINK_BACKUP_H */
