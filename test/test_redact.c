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

int main(void)
{
    test_a_key_frame_loses_its_key();
    test_other_frames_stay();
    printf("all redact tests passed\n");
}
