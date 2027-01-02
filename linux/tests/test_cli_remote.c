#include "cli_remote.h"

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

static bool parse(char **argv, int argc, BlinkRemoteCommand *out) {
    const char *error = NULL;
    return blink_cli_remote_parse(argc, argv, out, &error);
}

static void test_no_remote_command(void) {
    BlinkRemoteCommand cmd;
    char *plain[] = {"blink", NULL};
    CHECK(parse(plain, 1, &cmd));
    CHECK(cmd.kind == BLINK_REMOTE_NONE);

    /* Launch options are left for the normal option parser. */
    char *launch[] = {"blink", "--work-seconds", "15", NULL};
    CHECK(parse(launch, 3, &cmd));
    CHECK(cmd.kind == BLINK_REMOTE_NONE);
}

static void test_simple_commands(void) {
    BlinkRemoteCommand cmd;
    char *status[] = {"blink", "--status", NULL};
    CHECK(parse(status, 2, &cmd));
    CHECK(cmd.kind == BLINK_REMOTE_STATUS);

    char *resume[] = {"blink", "--resume", NULL};
    CHECK(parse(resume, 2, &cmd));
    CHECK(cmd.kind == BLINK_REMOTE_RESUME);

    char *break_now[] = {"blink", "--break-now", NULL};
    CHECK(parse(break_now, 2, &cmd));
    CHECK(cmd.kind == BLINK_REMOTE_BREAK_NOW);

    char *show_settings[] = {"blink", "--show-settings", NULL};
    CHECK(parse(show_settings, 2, &cmd));
    CHECK(cmd.kind == BLINK_REMOTE_SHOW_SETTINGS);

    char *show_stats[] = {"blink", "--show-stats", NULL};
    CHECK(parse(show_stats, 2, &cmd));
    CHECK(cmd.kind == BLINK_REMOTE_SHOW_STATS);
}

static void test_pause_forms(void) {
    BlinkRemoteCommand cmd;
    char *bare[] = {"blink", "--pause", NULL};
    CHECK(parse(bare, 2, &cmd));
    CHECK(cmd.kind == BLINK_REMOTE_PAUSE);
    CHECK(cmd.pause_minutes == 0);

    char *spaced[] = {"blink", "--pause", "30", NULL};
    CHECK(parse(spaced, 3, &cmd));
    CHECK(cmd.kind == BLINK_REMOTE_PAUSE);
    CHECK(cmd.pause_minutes == 30);

    char *joined[] = {"blink", "--pause=45", NULL};
    CHECK(parse(joined, 2, &cmd));
    CHECK(cmd.kind == BLINK_REMOTE_PAUSE);
    CHECK(cmd.pause_minutes == 45);
}

static void test_invalid_pause_minutes(void) {
    BlinkRemoteCommand cmd;
    const char *error = NULL;
    char *zero[] = {"blink", "--pause", "0", NULL};
    CHECK(!blink_cli_remote_parse(3, zero, &cmd, &error));
    CHECK(error != NULL);

    char *text[] = {"blink", "--pause=soon", NULL};
    CHECK(!parse(text, 2, &cmd));

    char *negative[] = {"blink", "--pause=-5", NULL};
    CHECK(!parse(negative, 2, &cmd));

    char *too_long[] = {"blink", "--pause", "10081", NULL};
    CHECK(!parse(too_long, 3, &cmd));

    char *fraction[] = {"blink", "--pause", "1.5", NULL};
    CHECK(!parse(fraction, 3, &cmd));
}

static void test_combinations_rejected(void) {
    BlinkRemoteCommand cmd;
    char *two[] = {"blink", "--status", "--resume", NULL};
    CHECK(!parse(two, 3, &cmd));

    char *mixed[] = {"blink", "--work-seconds", "15", "--status", NULL};
    CHECK(!parse(mixed, 4, &cmd));

    char *trailing[] = {"blink", "--status", "extra", NULL};
    CHECK(!parse(trailing, 3, &cmd));
}

static void test_encode_decode_roundtrip(void) {
    const BlinkRemoteCommand cases[] = {
        {BLINK_REMOTE_STATUS, 0},
        {BLINK_REMOTE_RESUME, 0},
        {BLINK_REMOTE_BREAK_NOW, 0},
        {BLINK_REMOTE_SHOW_SETTINGS, 0},
        {BLINK_REMOTE_SHOW_STATS, 0},
        {BLINK_REMOTE_PAUSE, 0},
        {BLINK_REMOTE_PAUSE, 30},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        char buf[32];
        BlinkRemoteCommand decoded;
        CHECK(blink_cli_remote_encode(&cases[i], buf, sizeof(buf)));
        CHECK(blink_cli_remote_decode(buf, &decoded));
        CHECK(decoded.kind == cases[i].kind);
        CHECK(decoded.pause_minutes == cases[i].pause_minutes);
    }

    BlinkRemoteCommand decoded;
    CHECK(!blink_cli_remote_decode("quit", &decoded));
    CHECK(!blink_cli_remote_decode("pause:soon", &decoded));
    CHECK(!blink_cli_remote_decode("", &decoded));

    char tiny[4];
    BlinkRemoteCommand status = {BLINK_REMOTE_STATUS, 0};
    CHECK(!blink_cli_remote_encode(&status, tiny, sizeof(tiny)));
}

int main(void) {
    test_no_remote_command();
    test_simple_commands();
    test_pause_forms();
    test_invalid_pause_minutes();
    test_combinations_rejected();
    test_encode_decode_roundtrip();
    printf("cli_remote tests passed\n");
    return 0;
}
