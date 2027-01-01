#ifndef BLINK_HOOKS_H
#define BLINK_HOOKS_H

#include <glib.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BLINK_HOOK_DEFAULT_TIMEOUT_MS 5000u

typedef enum {
    BLINK_HOOK_BREAK_START = 0,
    BLINK_HOOK_BREAK_END,
} BlinkHookEvent;

typedef struct {
    int64_t break_seconds;
    const char *break_type; /* e.g. "eye" or "movement" */
} BlinkHookMetadata;

typedef struct BlinkHooks BlinkHooks;

BlinkHooks *blink_hooks_new(void);
void blink_hooks_free(BlinkHooks *hooks);

/* Parse a command line into an argv array without invoking a shell.
 * Returns false for NULL, empty, whitespace-only, or malformed commands.
 * On true, caller frees *argv_out with g_strfreev(). */
bool blink_hooks_parse_command(const char *command,
                               char ***argv_out,
                               GError **error);

/* Build a child environment inheriting the current process environment plus
 * BLINK_EVENT, BLINK_BREAK_SECONDS, and BLINK_BREAK_TYPE.
 * Caller frees the returned array with g_strfreev(). */
char **blink_hooks_build_env(BlinkHookEvent event,
                             const BlinkHookMetadata *meta);

/* Spawn a hook command asynchronously with a timeout (0 uses default).
 * Never invokes a shell and never blocks the caller.
 * Returns true if the child process was spawned. */
bool blink_hooks_run_async(BlinkHooks *hooks,
                           const char *command,
                           BlinkHookEvent event,
                           const BlinkHookMetadata *meta,
                           guint timeout_ms);

/* Terminate and clean up any still-running hook processes. */
void blink_hooks_cancel_all(BlinkHooks *hooks);

/* Return the number of currently running hook processes. */
size_t blink_hooks_active_count(const BlinkHooks *hooks);

#endif /* BLINK_HOOKS_H */
