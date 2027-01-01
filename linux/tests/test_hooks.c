#include "hooks.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr)                                                            \
    do {                                                                       \
        if (!(expr)) {                                                         \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);    \
            exit(1);                                                           \
        }                                                                      \
    } while (0)

typedef struct {
    GMainLoop *loop;
    BlinkHooks *hooks;
    guint poll_id;
    guint deadline_id;
    bool timed_out;
} WaitCtx;

static void ignore_warnings(const gchar *log_domain,
                            GLogLevelFlags log_level,
                            const gchar *message,
                            gpointer user_data) {
    (void)log_domain;
    (void)log_level;
    (void)message;
    (void)user_data;
}

static gboolean poll_active(gpointer user_data) {
    WaitCtx *ctx = user_data;
    if (blink_hooks_active_count(ctx->hooks) == 0) {
        ctx->poll_id = 0;
        g_main_loop_quit(ctx->loop);
        return G_SOURCE_REMOVE;
    }
    return G_SOURCE_CONTINUE;
}

static gboolean on_wait_timeout(gpointer user_data) {
    WaitCtx *ctx = user_data;
    ctx->deadline_id = 0;
    ctx->timed_out = true;
    g_main_loop_quit(ctx->loop);
    return G_SOURCE_REMOVE;
}

static bool wait_for_idle(BlinkHooks *hooks, guint max_ms) {
    GMainLoop *loop = g_main_loop_new(NULL, FALSE);
    WaitCtx ctx = {.loop = loop, .hooks = hooks, .timed_out = false};
    ctx.poll_id = g_timeout_add(15, poll_active, &ctx);
    ctx.deadline_id = g_timeout_add(max_ms, on_wait_timeout, &ctx);
    if (blink_hooks_active_count(hooks) > 0) {
        g_main_loop_run(loop);
    }
    if (ctx.poll_id != 0) {
        g_source_remove(ctx.poll_id);
    }
    if (ctx.deadline_id != 0) {
        g_source_remove(ctx.deadline_id);
    }
    g_main_loop_unref(loop);
    return !ctx.timed_out && blink_hooks_active_count(hooks) == 0;
}

static void test_parse_command(void) {
    char **argv = NULL;
    GError *error = NULL;

    CHECK(!blink_hooks_parse_command(NULL, &argv, &error));
    CHECK(argv == NULL && error == NULL);

    CHECK(!blink_hooks_parse_command("", &argv, &error));
    CHECK(argv == NULL && error == NULL);

    CHECK(!blink_hooks_parse_command("   \t  ", &argv, &error));
    CHECK(argv == NULL && error == NULL);

    CHECK(blink_hooks_parse_command("  playerctl \"play-pause\"  ", &argv,
                                    &error));
    CHECK(error == NULL);
    CHECK(argv != NULL);
    CHECK(strcmp(argv[0], "playerctl") == 0);
    CHECK(strcmp(argv[1], "play-pause") == 0);
    CHECK(argv[2] == NULL);
    g_strfreev(argv);

    /* Shell metacharacters are passed literally, never interpreted by a shell. */
    CHECK(blink_hooks_parse_command("echo hello; touch /tmp/should-not-exist",
                                    &argv, &error));
    CHECK(strcmp(argv[0], "echo") == 0);
    CHECK(strcmp(argv[1], "hello;") == 0);
    CHECK(strcmp(argv[2], "touch") == 0);
    CHECK(strcmp(argv[3], "/tmp/should-not-exist") == 0);
    CHECK(argv[4] == NULL);
    g_strfreev(argv);

    CHECK(!blink_hooks_parse_command("echo 'unterminated", &argv, &error));
    CHECK(error != NULL);
    g_clear_error(&error);
}

static void test_build_env(void) {
    BlinkHookMetadata meta = {
        .break_seconds = 20,
        .break_type = "movement",
    };
    char **envp = blink_hooks_build_env(BLINK_HOOK_BREAK_START, &meta);
    CHECK(envp != NULL);
    CHECK(strcmp(g_environ_getenv(envp, "BLINK_EVENT"), "break_start") == 0);
    CHECK(strcmp(g_environ_getenv(envp, "BLINK_BREAK_SECONDS"), "20") == 0);
    CHECK(strcmp(g_environ_getenv(envp, "BLINK_BREAK_TYPE"), "movement") == 0);
    g_strfreev(envp);

    envp = blink_hooks_build_env(BLINK_HOOK_BREAK_END, NULL);
    CHECK(strcmp(g_environ_getenv(envp, "BLINK_EVENT"), "break_end") == 0);
    CHECK(strcmp(g_environ_getenv(envp, "BLINK_BREAK_SECONDS"), "0") == 0);
    CHECK(strcmp(g_environ_getenv(envp, "BLINK_BREAK_TYPE"), "eye") == 0);
    g_strfreev(envp);
}

static void test_async_execution_env_and_no_shell(const char *tmp_dir) {
    BlinkHooks *hooks = blink_hooks_new();
    CHECK(hooks != NULL);

    char *script_path = g_build_filename(tmp_dir, "hook.sh", NULL);
    char *out_path = g_build_filename(tmp_dir, "out.txt", NULL);
    char *sentinel_path = g_build_filename(tmp_dir, "injected", NULL);

    const char *script =
        "#!/bin/sh\n"
        "printf '%s|%s|%s|%s\\n' \"$BLINK_EVENT\" \"$BLINK_BREAK_SECONDS\" "
        "\"$BLINK_BREAK_TYPE\" \"$1\" > \"$2\"\n";
    CHECK(g_file_set_contents(script_path, script, -1, NULL));
    CHECK(g_chmod(script_path, 0755) == 0);

    BlinkHookMetadata meta = {
        .break_seconds = 30,
        .break_type = "eye",
    };

    char *cmd = g_strdup_printf("%s 'arg;touch %s' %s", script_path,
                                sentinel_path, out_path);
    CHECK(blink_hooks_run_async(hooks, cmd, BLINK_HOOK_BREAK_START, &meta,
                                2000));
    g_free(cmd);

    CHECK(wait_for_idle(hooks, 2000));
    CHECK(!g_file_test(sentinel_path, G_FILE_TEST_EXISTS));

    char *content = NULL;
    CHECK(g_file_get_contents(out_path, &content, NULL, NULL));
    char *expected = g_strdup_printf("break_start|30|eye|arg;touch %s\n",
                                     sentinel_path);
    CHECK(strcmp(content, expected) == 0);
    g_free(expected);
    g_free(content);

    g_unlink(out_path);
    g_unlink(script_path);
    g_free(sentinel_path);
    g_free(out_path);
    g_free(script_path);
    blink_hooks_free(hooks);
}

static void test_timeout_and_failures(void) {
    guint handler_id = g_log_set_handler(NULL, G_LOG_LEVEL_WARNING,
                                         ignore_warnings, NULL);
    BlinkHooks *hooks = blink_hooks_new();

    /* Empty / missing executable fails cleanly without tracking a job. */
    CHECK(!blink_hooks_run_async(hooks, "", BLINK_HOOK_BREAK_START, NULL, 500));
    CHECK(!blink_hooks_run_async(hooks, "/nonexistent/blink-hook-binary",
                                 BLINK_HOOK_BREAK_START, NULL, 500));
    CHECK(blink_hooks_active_count(hooks) == 0);

    /* Non-zero exit is reaped cleanly. */
    CHECK(blink_hooks_run_async(hooks, "false", BLINK_HOOK_BREAK_END, NULL,
                                1000));
    CHECK(wait_for_idle(hooks, 1500));

    /* Hanging command is terminated promptly on timeout. */
    gint64 start_us = g_get_monotonic_time();
    CHECK(blink_hooks_run_async(hooks, "sleep 30", BLINK_HOOK_BREAK_START, NULL,
                                150));
    CHECK(blink_hooks_active_count(hooks) == 1);
    CHECK(wait_for_idle(hooks, 2000));
    gint64 elapsed_ms = (g_get_monotonic_time() - start_us) / 1000;
    CHECK(elapsed_ms < 2000);

    /* Cancel during free cleans up active child safely. */
    CHECK(blink_hooks_run_async(hooks, "sleep 30", BLINK_HOOK_BREAK_END, NULL,
                                5000));
    CHECK(blink_hooks_active_count(hooks) == 1);
    blink_hooks_free(hooks);

    g_log_remove_handler(NULL, handler_id);
}

int main(void) {
    char *tmp_dir = g_dir_make_tmp("blink-hooks-test-XXXXXX", NULL);
    CHECK(tmp_dir != NULL);

    test_parse_command();
    test_build_env();
    test_async_execution_env_and_no_shell(tmp_dir);
    test_timeout_and_failures();

    g_rmdir(tmp_dir);
    g_free(tmp_dir);
    printf("All hooks tests passed.\n");
    return 0;
}
