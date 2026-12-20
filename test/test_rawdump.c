// Host unit tests for src/rawdump.c.
//
//   gcc -std=gnu11 -Wall -Wextra -Werror -I src src/rawdump.c test/test_rawdump.c -o test_rawdump && ./test_rawdump
#include "rawdump.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __func__, __LINE__, #c); exit(1); } } while (0)

static const uint8_t FRAME[4] = { 0x01, 0x02, 0x03, 0x04 };
static const char *const ROUTINE = "online,mac-ack,txsleep";    // the configured default

static void test_a_frame_is_kept(void)
{
    rawdump_t d = { 0 };
    rawdump_add(&d, "txcmd ", 'H', FRAME, sizeof FRAME, 100, ROUTINE);
    CHECK(d.count == 1);
    rawdump_frame_t out[1];
    CHECK(rawdump_copy(&d, out, 0, 1) == 1);
    CHECK(!strcmp(out[0].tag, "txcmd"));    // the trailing space of listen.c is dropped
    CHECK(out[0].role == 'H');
    CHECK(out[0].len == sizeof FRAME);
    CHECK(!memcmp(out[0].bytes, FRAME, sizeof FRAME));
    CHECK(out[0].at == 100);
}

// The routine check-in cycle is never kept, unlike a rarer frame.
static void test_routine_tags_are_not_kept(void)
{
    CHECK(tag_is_routine("online", ROUTINE));
    CHECK(tag_is_routine("mac-ack", ROUTINE));
    CHECK(tag_is_routine("txsleep", ROUTINE));
    CHECK(!tag_is_routine("txcmd", ROUTINE));

    rawdump_t d = { 0 };
    rawdump_add(&d, "online ", 'H', FRAME, sizeof FRAME, 1, ROUTINE);
    rawdump_add(&d, "mac-ack ", 'F', FRAME, sizeof FRAME, 2, ROUTINE);
    rawdump_add(&d, "txsleep ", 'H', FRAME, sizeof FRAME, 3, ROUTINE);
    CHECK(d.count == 0);
    rawdump_add(&d, "txcmd ", 'H', FRAME, sizeof FRAME, 4, ROUTINE);
    CHECK(d.count == 1);
}

// The list is configured text, not a built-in set: a different list changes what is routine,
// spaces around a tag are ignored, and an empty list filters nothing.
static void test_routine_list_is_configurable(void)
{
    CHECK(tag_is_routine("online", "online"));
    CHECK(!tag_is_routine("online", "mac-ack,txsleep"));
    CHECK(tag_is_routine("txcmd", "online, txcmd , mac-ack"));    // spaces around a tag
    CHECK(!tag_is_routine("online", ""));
    CHECK(!tag_is_routine("online", NULL));

    rawdump_t d = { 0 };
    rawdump_add(&d, "online ", 'H', FRAME, sizeof FRAME, 1, "");
    CHECK(d.count == 1);    // nothing is routine with an empty list
}

// alternates tags so consecutive frames never collapse into one slot
static const char *alt_tag(int i) { return (i % 2) ? "txcmd " : "data "; }

static void test_order_is_oldest_first(void)
{
    rawdump_t d = { 0 };
    for (int i = 0; i < 5; i++) rawdump_add(&d, alt_tag(i), 'H', FRAME, sizeof FRAME, i, ROUTINE);
    rawdump_frame_t out[5];
    CHECK(rawdump_copy(&d, out, 0, 5) == 5);
    for (int i = 0; i < 5; i++) CHECK(out[i].at == i);
}

static void test_oldest_dropped_once_full(void)
{
    rawdump_t d = { 0 };
    for (int i = 0; i < RAWDUMP_FRAMES + 3; i++)
        rawdump_add(&d, alt_tag(i), 'H', FRAME, sizeof FRAME, i, ROUTINE);
    CHECK(d.count == RAWDUMP_FRAMES);
    rawdump_frame_t out[RAWDUMP_FRAMES];
    CHECK(rawdump_copy(&d, out, 0, RAWDUMP_FRAMES) == RAWDUMP_FRAMES);
    // the three oldest (at == 0, 1, 2) were overwritten
    CHECK(out[0].at == 3);
    CHECK(out[RAWDUMP_FRAMES - 1].at == RAWDUMP_FRAMES + 2);
}

// A non-routine tag repeated in a row still takes a new slot each time.
static void test_repeated_non_routine_tag_is_not_collapsed(void)
{
    rawdump_t d = { 0 };
    rawdump_add(&d, "resync ", 'H', FRAME, sizeof FRAME, 1, ROUTINE);
    rawdump_add(&d, "resync ", 'H', FRAME, sizeof FRAME, 2, ROUTINE);
    CHECK(d.count == 2);
}

static void test_empty_or_too_short_frame_is_not_kept(void)
{
    rawdump_t d = { 0 };
    rawdump_add(&d, "txcmd ", 'H', FRAME, 0, 1, ROUTINE);
    rawdump_add(&d, "txcmd ", 'H', NULL, sizeof FRAME, 2, ROUTINE);
    CHECK(d.count == 0);
}

// The page reads the ring a slice at a time, from the from'th oldest (hub_rawdump).
// Log tags carry a trailing space (hub_log_str passes them as they are).
static void test_trailing_space_on_the_tag_is_ignored(void)
{
    CHECK(tag_is_routine("online ", "online,mac-ack") == 1);
    CHECK(tag_is_routine("online", "online,mac-ack") == 1);
    CHECK(tag_is_routine("onlin ", "online,mac-ack") == 0);
    CHECK(tag_is_routine("txcmd-ack ", "online,ack") == 0);
}

static void test_slices_cover_the_ring_once(void)
{
    rawdump_t d = { 0 };
    for (int i = 0; i < RAWDUMP_FRAMES + 3; i++)
        rawdump_add(&d, alt_tag(i), 'H', FRAME, sizeof FRAME, i, ROUTINE);
    rawdump_frame_t out[4];
    int seen = 0, n;
    while ((n = rawdump_copy(&d, out, seen, 4)) > 0) {
        for (int i = 0; i < n; i++) CHECK(out[i].at == 3 + seen + i);
        seen += n;
    }
    CHECK(seen == RAWDUMP_FRAMES);
    CHECK(rawdump_copy(&d, out, RAWDUMP_FRAMES, 4) == 0);
}

static void test_clear_empties_the_ring(void)
{
    rawdump_t d = { 0 };
    rawdump_add(&d, "txcmd ", 'H', FRAME, sizeof FRAME, 1, ROUTINE);
    rawdump_clear(&d);
    CHECK(d.count == 0);
    rawdump_frame_t out[1];
    CHECK(rawdump_copy(&d, out, 0, 1) == 0);
}

int main(void)
{
    test_a_frame_is_kept();
    test_routine_tags_are_not_kept();
    test_routine_list_is_configurable();
    test_order_is_oldest_first();
    test_oldest_dropped_once_full();
    test_repeated_non_routine_tag_is_not_collapsed();
    test_empty_or_too_short_frame_is_not_kept();
    test_trailing_space_on_the_tag_is_ignored();
    test_slices_cover_the_ring_once();
    test_clear_empties_the_ring();
    printf("ok\n");
    return 0;
}
