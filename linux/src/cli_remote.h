#ifndef BLINK_CLI_REMOTE_H
#define BLINK_CLI_REMOTE_H

#include <stdbool.h>
#include <stddef.h>

/* Remote control commands accepted by the Linux CLI. Parsing lives here,
 * away from GTK, so it can be unit tested without a display or a running
 * instance. The parsed command is forwarded to the primary instance through
 * the existing single instance GApplication mechanism. */

typedef enum {
    BLINK_REMOTE_NONE = 0,
    BLINK_REMOTE_STATUS,
    BLINK_REMOTE_PAUSE,
    BLINK_REMOTE_RESUME,
    BLINK_REMOTE_BREAK_NOW,
    BLINK_REMOTE_SHOW_SETTINGS,
    BLINK_REMOTE_SHOW_STATS,
} BlinkRemoteCommandKind;

typedef struct {
    BlinkRemoteCommandKind kind;
    /* Pause duration in minutes. Zero means pause indefinitely. */
    long pause_minutes;
} BlinkRemoteCommand;

/* Longest timed pause accepted from the command line: one week. */
#define BLINK_REMOTE_MAX_PAUSE_MINUTES 10080L

/* Scan argv for a remote command. Arguments that are not remote commands
 * are left for the normal option parser when no remote command is present.
 * A remote command must stand alone, so combining one with launch options
 * or a second remote command is an error. On failure returns false and
 * points *error at a static message when error is not NULL. */
bool blink_cli_remote_parse(int argc,
                            char **argv,
                            BlinkRemoteCommand *out,
                            const char **error);

/* Encode a parsed command as one internal option value that can be passed
 * through GApplication to the primary instance. Returns false when the
 * buffer is too small or the command is not a remote command. */
bool blink_cli_remote_encode(const BlinkRemoteCommand *command,
                             char *buf,
                             size_t buf_size);

/* Decode a value produced by blink_cli_remote_encode. */
bool blink_cli_remote_decode(const char *text, BlinkRemoteCommand *out);

#endif /* BLINK_CLI_REMOTE_H */
