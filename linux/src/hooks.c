#include "hooks.h"

#include <errno.h>
#include <signal.h>
#include <sys/types.h>

#define BLINK_HOOK_KILL_GRACE_MS 500u

typedef struct {
    BlinkHooks *owner;
    GPid pid;
    guint watch_id;
    guint timeout_id;
    guint kill_id;
    BlinkHookEvent event;
    guint timeout_ms;
    bool timed_out;
} HookJob;

struct BlinkHooks {
    GPtrArray *jobs;
};

static const char *hook_event_name(BlinkHookEvent event) {
    switch (event) {
    case BLINK_HOOK_BREAK_START:
        return "break_start";
    case BLINK_HOOK_BREAK_END:
        return "break_end";
    default:
        return "unknown";
    }
}

static void job_cancel_timers(HookJob *job) {
    if (job->timeout_id != 0) {
        g_source_remove(job->timeout_id);
        job->timeout_id = 0;
    }
    if (job->kill_id != 0) {
        g_source_remove(job->kill_id);
        job->kill_id = 0;
    }
}

static void job_free(HookJob *job) {
    if (job == NULL) {
        return;
    }
    job_cancel_timers(job);
    if (job->watch_id != 0) {
        g_source_remove(job->watch_id);
        job->watch_id = 0;
    }
    if (job->pid != 0) {
        g_spawn_close_pid(job->pid);
        job->pid = 0;
    }
    g_free(job);
}

static gboolean on_job_kill(gpointer user_data) {
    HookJob *job = user_data;
    job->kill_id = 0;
    if (job->pid > 0) {
        if (kill((pid_t)job->pid, SIGKILL) != 0 && errno != ESRCH) {
            g_warning("blink: failed to SIGKILL %s hook pid %d: %s",
                      hook_event_name(job->event), (int)job->pid,
                      g_strerror(errno));
        }
    }
    return G_SOURCE_REMOVE;
}

static gboolean on_job_timeout(gpointer user_data) {
    HookJob *job = user_data;
    job->timeout_id = 0;
    job->timed_out = true;
    if (job->pid > 0) {
        g_warning("blink: %s hook pid %d timed out after %u ms; terminating",
                  hook_event_name(job->event), (int)job->pid, job->timeout_ms);
        if (kill((pid_t)job->pid, SIGTERM) != 0 && errno != ESRCH) {
            g_warning("blink: failed to SIGTERM %s hook pid %d: %s",
                      hook_event_name(job->event), (int)job->pid,
                      g_strerror(errno));
        }
        job->kill_id =
            g_timeout_add(BLINK_HOOK_KILL_GRACE_MS, on_job_kill, job);
    }
    return G_SOURCE_REMOVE;
}

static void on_job_exited(GPid pid, gint wait_status, gpointer user_data) {
    HookJob *job = user_data;
    BlinkHooks *hooks = job->owner;

    job->watch_id = 0;
    job_cancel_timers(job);

    if (!job->timed_out) {
        GError *error = NULL;
#if GLIB_CHECK_VERSION(2, 70, 0)
        gboolean ok = g_spawn_check_wait_status(wait_status, &error);
#else
        gboolean ok = g_spawn_check_exit_status(wait_status, &error);
#endif
        if (!ok) {
            g_warning("blink: %s hook pid %d failed: %s",
                      hook_event_name(job->event), (int)pid,
                      error != NULL ? error->message : "unknown error");
            g_clear_error(&error);
        }
    }

    g_spawn_close_pid(pid);
    job->pid = 0;

    if (hooks != NULL && hooks->jobs != NULL) {
        g_ptr_array_remove(hooks->jobs, job);
    }
    g_free(job);
}

BlinkHooks *blink_hooks_new(void) {
    BlinkHooks *hooks = g_new0(BlinkHooks, 1);
    hooks->jobs = g_ptr_array_new();
    return hooks;
}

void blink_hooks_cancel_all(BlinkHooks *hooks) {
    if (hooks == NULL || hooks->jobs == NULL) {
        return;
    }

    while (hooks->jobs->len > 0) {
        HookJob *job = g_ptr_array_index(hooks->jobs, hooks->jobs->len - 1);
        g_ptr_array_remove_index(hooks->jobs, hooks->jobs->len - 1);
        job->owner = NULL;
        if (job->pid > 0) {
            (void)kill((pid_t)job->pid, SIGTERM);
        }
        job_free(job);
    }
}

void blink_hooks_free(BlinkHooks *hooks) {
    if (hooks == NULL) {
        return;
    }
    blink_hooks_cancel_all(hooks);
    if (hooks->jobs != NULL) {
        g_ptr_array_free(hooks->jobs, TRUE);
        hooks->jobs = NULL;
    }
    g_free(hooks);
}

size_t blink_hooks_active_count(const BlinkHooks *hooks) {
    if (hooks == NULL || hooks->jobs == NULL) {
        return 0;
    }
    return (size_t)hooks->jobs->len;
}

bool blink_hooks_parse_command(const char *command,
                               char ***argv_out,
                               GError **error) {
    if (argv_out != NULL) {
        *argv_out = NULL;
    }
    if (command == NULL) {
        return false;
    }

    char *trimmed = g_strstrip(g_strdup(command));
    if (trimmed[0] == '\0') {
        g_free(trimmed);
        return false;
    }

    int argc = 0;
    char **argv = NULL;
    gboolean ok = g_shell_parse_argv(trimmed, &argc, &argv, error);
    g_free(trimmed);

    if (!ok || argc <= 0 || argv == NULL || argv[0] == NULL ||
        argv[0][0] == '\0') {
        g_strfreev(argv);
        return false;
    }

    if (argv_out != NULL) {
        *argv_out = argv;
    } else {
        g_strfreev(argv);
    }
    return true;
}

char **blink_hooks_build_env(BlinkHookEvent event,
                             const BlinkHookMetadata *meta) {
    char **envp = g_get_environ();

    envp = g_environ_setenv(envp, "BLINK_EVENT", hook_event_name(event), TRUE);

    int64_t seconds = 0;
    const char *break_type = "eye";
    if (meta != NULL) {
        if (meta->break_seconds > 0) {
            seconds = meta->break_seconds;
        }
        if (meta->break_type != NULL && meta->break_type[0] != '\0') {
            break_type = meta->break_type;
        }
    }

    char *seconds_str = g_strdup_printf("%" G_GINT64_FORMAT, (gint64)seconds);
    envp = g_environ_setenv(envp, "BLINK_BREAK_SECONDS", seconds_str, TRUE);
    g_free(seconds_str);

    envp = g_environ_setenv(envp, "BLINK_BREAK_TYPE", break_type, TRUE);
    return envp;
}

bool blink_hooks_run_async(BlinkHooks *hooks,
                           const char *command,
                           BlinkHookEvent event,
                           const BlinkHookMetadata *meta,
                           guint timeout_ms) {
    if (hooks == NULL || hooks->jobs == NULL || command == NULL) {
        return false;
    }

    GError *error = NULL;
    char **argv = NULL;
    if (!blink_hooks_parse_command(command, &argv, &error)) {
        if (error != NULL) {
            g_warning("blink: invalid %s hook command: %s",
                      hook_event_name(event), error->message);
            g_error_free(error);
        }
        return false;
    }

    char **envp = blink_hooks_build_env(event, meta);
    GPid pid = 0;
    gboolean spawned = g_spawn_async(
        NULL, argv, envp,
        G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD |
            G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
        NULL, NULL, &pid, &error);

    g_strfreev(envp);
    g_strfreev(argv);

    if (!spawned) {
        g_warning("blink: failed to run %s hook: %s", hook_event_name(event),
                  error != NULL ? error->message : "unknown error");
        g_clear_error(&error);
        return false;
    }

    guint effective_timeout =
        timeout_ms > 0 ? timeout_ms : BLINK_HOOK_DEFAULT_TIMEOUT_MS;

    HookJob *job = g_new0(HookJob, 1);
    job->owner = hooks;
    job->pid = pid;
    job->event = event;
    job->timeout_ms = effective_timeout;
    job->watch_id = g_child_watch_add(pid, on_job_exited, job);
    job->timeout_id = g_timeout_add(effective_timeout, on_job_timeout, job);

    g_ptr_array_add(hooks->jobs, job);
    return true;
}
