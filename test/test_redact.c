// Host unit tests for src/redact.c.
//
//   gcc -std=gnu11 -Wall -Wextra -Werror -I src src/redact.c src/surenet_key.c src/record.c test/test_redact.c -o test_redact && ./test_redact
#include "record.h"
#include "redact.h"
#include "surenet_key.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __func__, __LINE__, #c); exit(1); } } while (0)

// The frame assigning a key: nothing of its 16 key bytes is left, its type and number are.
static void test_a_key_frame_loses_its_key(void)
{
    uint8_t key[SN_KEY_LEN], frame[SN_KEY_FRAME_LEN];
    for (int i = 0; i < SN_KEY_LEN; i++) key[i] = (uint8_t)(0x11 * i + 3);
    sn_build_key_frame(key, frame);
    frame[1] = 0x5a;
    char hex[2 * SN_KEY_FRAME_LEN + 1];
    rec_to_hex(frame, sizeof frame, hex);
    redact_key_frame(hex);
    CHECK(!strcmp(hex, "0e5a********************************"));
}

static void test_other_frames_stay(void)
{
    char data[] = "01020304aabbccdd", shorter[] = "0e5a", empty[] = "";
    redact_key_frame(data);
    redact_key_frame(shorter);
    redact_key_frame(empty);
    CHECK(!strcmp(data, "01020304aabbccdd"));
    CHECK(!strcmp(shorter, "0e5a"));
    CHECK(!strcmp(empty, ""));
}

// What the hub and the flap tell each other enciphered: only the clear head is left.
static void test_an_enciphered_frame_is_cut(void)
{
    char data[280] = "data 01023f4b00112233445566778899aabbccdd";
    CHECK(redact_log_line(data, sizeof data));
    CHECK(!strcmp(data, "data 01023f4b… (18 bytes)"));
    char own[280] = "txcmd 01ff3f4b001122334455667788";
    CHECK(redact_log_line(own, sizeof own));
    CHECK(!strcmp(own, "txcmd 01ff3f4b… (13 bytes)"));
    char queued[280] = "cmd-queued 010045174400112233445566";    // 12 bytes, a register flap
    CHECK(redact_log_line(queued, sizeof queued));
    CHECK(!strcmp(queued, "cmd-queued 01004517… (12 bytes)"));
}

static void test_other_lines_stay(void)
{
    const char *lines[] = {
        "online 0815a6c70c2200", "ack 0201ff", "listen-hub 0102030405060708", "bridge CURFEW: 1 window",
        "bridge 0102030405060708090a0b0c0d and text", "boot-crumbs 01020304", "ver 0.1.3", "data", "",
        "resync 020102030405060708090a0b0c0d",
    };
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; i++) {
        char line[280];
        snprintf(line, sizeof line, "%s", lines[i]);
        CHECK(!redact_log_line(line, sizeof line));
        CHECK(!strcmp(line, lines[i]));
    }
}

// A line as long as its buffer: never written past its end.
static void test_a_full_line(void)
{
    struct { char line[40]; char after[4]; } b;
    memcpy(b.after, "end", 4);
    memcpy(b.line, "data 01", 7);
    memset(b.line + 7, '1', sizeof b.line - 8);
    b.line[sizeof b.line - 1] = '\0';
    CHECK(redact_log_line(b.line, sizeof b.line));
    CHECK(strlen(b.line) < sizeof b.line);
    CHECK(!strcmp(b.after, "end"));
}

int main(void)
{
    test_a_key_frame_loses_its_key();
    test_other_frames_stay();
    test_an_enciphered_frame_is_cut();
    test_other_lines_stay();
    test_a_full_line();
    printf("all redact tests passed\n");
}
