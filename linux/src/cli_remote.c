#include "cli_remote.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool fail(const char **error, const char *message) {
    if (error != NULL) {
        *error = message;
    }
    return false;
}

static bool parse_minutes(const char *text, long *out) {
    if (text == NULL || *text == '\0') {
        return false;
    }
    for (const char *p = text; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') {
            return false;
        }
    }
    char *end = NULL;
    long value = strtol(text, &end, 10);
    if (end == text || *end != '\0' || value < 1 ||
        value > BLINK_REMOTE_MAX_PAUSE_MINUTES) {
        return false;
    }
    *out = value;
    return true;
}

bool blink_cli_remote_parse(int argc,
                            char **argv,
                            BlinkRemoteCommand *out,
                            const char **error) {
    if (out == NULL || argv == NULL || argc < 1) {
        return fail(error, "invalid arguments");
    }
    out->kind = BLINK_REMOTE_NONE;
    out->pause_minutes = 0;
    if (error != NULL) {
        *error = NULL;
    }

    bool saw_other_arg = false;
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        BlinkRemoteCommandKind kind = BLINK_REMOTE_NONE;
        long minutes = 0;

        if (strcmp(arg, "--status") == 0) {
            kind = BLINK_REMOTE_STATUS;
        } else if (strcmp(arg, "--resume") == 0) {
            kind = BLINK_REMOTE_RESUME;
        } else if (strcmp(arg, "--break-now") == 0) {
            kind = BLINK_REMOTE_BREAK_NOW;
        } else if (strcmp(arg, "--show-settings") == 0) {
            kind = BLINK_REMOTE_SHOW_SETTINGS;
        } else if (strcmp(arg, "--show-stats") == 0) {
            kind = BLINK_REMOTE_SHOW_STATS;
        } else if (strcmp(arg, "--pause") == 0) {
            kind = BLINK_REMOTE_PAUSE;
            /* An optional following value is the pause length. Anything
             * starting with a dash is another option, not a duration. */
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                if (!parse_minutes(argv[i + 1], &minutes)) {
                    return fail(error,
                                "--pause minutes must be a whole number "
                                "between 1 and 10080");
                }
                i++;
            }
        } else if (strncmp(arg, "--pause=", 8) == 0) {
            kind = BLINK_REMOTE_PAUSE;
            if (!parse_minutes(arg + 8, &minutes)) {
                return fail(error,
                            "--pause minutes must be a whole number "
                            "between 1 and 10080");
            }
        }

        if (kind == BLINK_REMOTE_NONE) {
            if (out->kind != BLINK_REMOTE_NONE) {
                return fail(error,
                            "remote commands cannot be combined with "
                            "other options");
            }
            saw_other_arg = true;
            continue;
        }
        if (saw_other_arg) {
            return fail(error,
                        "remote commands cannot be combined with "
                        "other options");
        }
        if (out->kind != BLINK_REMOTE_NONE) {
            return fail(error, "use only one remote command at a time");
        }
        out->kind = kind;
        out->pause_minutes = minutes;
    }

    return true;
}

bool blink_cli_remote_encode(const BlinkRemoteCommand *command,
                             char *buf,
                             size_t buf_size) {
    if (command == NULL || buf == NULL || buf_size == 0) {
        return false;
    }
    int written = -1;
    switch (command->kind) {
    case BLINK_REMOTE_STATUS:
        written = snprintf(buf, buf_size, "status");
        break;
    case BLINK_REMOTE_RESUME:
        written = snprintf(buf, buf_size, "resume");
        break;
    case BLINK_REMOTE_BREAK_NOW:
        written = snprintf(buf, buf_size, "break-now");
        break;
    case BLINK_REMOTE_SHOW_SETTINGS:
        written = snprintf(buf, buf_size, "show-settings");
        break;
    case BLINK_REMOTE_SHOW_STATS:
        written = snprintf(buf, buf_size, "show-stats");
        break;
    case BLINK_REMOTE_PAUSE:
        if (command->pause_minutes < 0 ||
            command->pause_minutes > BLINK_REMOTE_MAX_PAUSE_MINUTES) {
            return false;
        }
        written = snprintf(buf, buf_size, "pause:%ld",
                           command->pause_minutes);
        break;
    case BLINK_REMOTE_NONE:
    default:
        return false;
    }
    return written >= 0 && (size_t)written < buf_size;
}

bool blink_cli_remote_decode(const char *text, BlinkRemoteCommand *out) {
    if (text == NULL || out == NULL) {
        return false;
    }
    out->kind = BLINK_REMOTE_NONE;
    out->pause_minutes = 0;

    if (strcmp(text, "status") == 0) {
        out->kind = BLINK_REMOTE_STATUS;
    } else if (strcmp(text, "resume") == 0) {
        out->kind = BLINK_REMOTE_RESUME;
    } else if (strcmp(text, "break-now") == 0) {
        out->kind = BLINK_REMOTE_BREAK_NOW;
    } else if (strcmp(text, "show-settings") == 0) {
        out->kind = BLINK_REMOTE_SHOW_SETTINGS;
    } else if (strcmp(text, "show-stats") == 0) {
        out->kind = BLINK_REMOTE_SHOW_STATS;
    } else if (strncmp(text, "pause:", 6) == 0) {
        long minutes = 0;
        if (strcmp(text + 6, "0") == 0) {
            minutes = 0;
        } else if (!parse_minutes(text + 6, &minutes)) {
            return false;
        }
        out->kind = BLINK_REMOTE_PAUSE;
        out->pause_minutes = minutes;
    } else {
        return false;
    }
    return true;
}
