// Host unit tests for src/rawdump.c.
//
//   gcc -std=gnu11 -Wall -Wextra -Werror -I src src/rawdump.c test/test_rawdump.c -o test_rawdump && ./test_rawdump
#include "rawdump.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __func__, __LINE__, #c); exit(1); } } while (0)

static const uint8_t FRAME[4] = { 0x01, 0x02, 0x03, 0x04 };

static void test_a_frame_is_kept(void)
{
    rawdump_t d = { 0 };
    rawdump_add(&d, "txcmd ", 'H', FRAME, sizeof FRAME, 100);
    CHECK(d.count == 1);
    rawdump_frame_t out[1];
    CHECK(rawdump_copy(&d, out, 1) == 1);
    CHECK(!strcmp(out[0].tag, "txcmd"));    // the trailing space of listen.c is dropped
    CHECK(out[0].role == 'H');
    CHECK(out[0].len == sizeof FRAME);
    CHECK(!memcmp(out[0].bytes, FRAME, sizeof FRAME));
    CHECK(out[0].at == 100);
}

// Every frame is kept, unlike capture.c: no tag is filtered out.
static void test_nothing_is_filtered(void)
{
    rawdump_t d = { 0 };
    rawdump_add(&d, "online ", 'H', FRAME, sizeof FRAME, 1);
    rawdump_add(&d, "mac-ack ", 'F', FRAME, sizeof FRAME, 2);
    CHECK(d.count == 2);
}

static void test_order_is_oldest_first(void)
{
    rawdump_t d = { 0 };
    for (int i = 0; i < 5; i++) rawdump_add(&d, "online ", 'H', FRAME, sizeof FRAME, i);
    rawdump_frame_t out[5];
    CHECK(rawdump_copy(&d, out, 5) == 5);
    for (int i = 0; i < 5; i++) CHECK(out[i].at == i);
}

static void test_oldest_dropped_once_full(void)
{
    rawdump_t d = { 0 };
    for (int i = 0; i < RAWDUMP_FRAMES + 3; i++) rawdump_add(&d, "online ", 'H', FRAME, sizeof FRAME, i);
    CHECK(d.count == RAWDUMP_FRAMES);
    rawdump_frame_t out[RAWDUMP_FRAMES];
    CHECK(rawdump_copy(&d, out, RAWDUMP_FRAMES) == RAWDUMP_FRAMES);
    // the three oldest (at == 0, 1, 2) were overwritten
    CHECK(out[0].at == 3);
    CHECK(out[RAWDUMP_FRAMES - 1].at == RAWDUMP_FRAMES + 2);
}

static void test_empty_or_too_short_frame_is_not_kept(void)
{
    rawdump_t d = { 0 };
    rawdump_add(&d, "online ", 'H', FRAME, 0, 1);
    rawdump_add(&d, "online ", 'H', NULL, sizeof FRAME, 2);
    CHECK(d.count == 0);
}

static void test_clear_empties_the_ring(void)
{
    rawdump_t d = { 0 };
    rawdump_add(&d, "online ", 'H', FRAME, sizeof FRAME, 1);
    rawdump_clear(&d);
    CHECK(d.count == 0);
    rawdump_frame_t out[1];
    CHECK(rawdump_copy(&d, out, 1) == 0);
}

int main(void)
{
    test_a_frame_is_kept();
    test_nothing_is_filtered();
    test_order_is_oldest_first();
    test_oldest_dropped_once_full();
    test_empty_or_too_short_frame_is_not_kept();
    test_clear_empties_the_ring();
    printf("ok\n");
    return 0;
}
