// Host unit tests for src/rssi.c.
//
//   gcc -std=gnu11 -Wall -Wextra -Werror -I src src/rssi.c test/test_rssi.c -o test_rssi && ./test_rssi
#include "rssi.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __func__, __LINE__, #c); exit(1); } } while (0)

static void test_average(void)
{
    rssi_t r = { 0 };
    int dbm = 0;
    CHECK(!rssi_get(&r, 0, &dbm));    // nothing heard yet
    rssi_add(&r, -54, 1000);
    CHECK(rssi_get(&r, 1000, &dbm) && dbm == -54);
    // one weak frame moves it little, many of them all the way
    rssi_add(&r, -86, 2000);
    CHECK(rssi_get(&r, 2000, &dbm) && dbm == -58);
    for (int i = 0; i < 60; i++) rssi_add(&r, -86, 3000 + i);
    CHECK(rssi_get(&r, 4000, &dbm) && dbm == -86);
}

static void test_silence(void)
{
    rssi_t r = { 0 };
    int dbm = 0;
    rssi_add(&r, -50, 0);
    CHECK(rssi_get(&r, RSSI_SILENT_MS, &dbm));
    CHECK(!rssi_get(&r, RSSI_SILENT_MS + 1, &dbm));
    // heard again, elsewhere maybe: the old average does not count
    rssi_add(&r, -80, RSSI_SILENT_MS + 1000);
    CHECK(rssi_get(&r, RSSI_SILENT_MS + 1000, &dbm) && dbm == -80);
}

// The flap checks in every 5 s: a few may be missed, but without its batteries it is soon told lost.
static void test_batteries_out(void)
{
    rssi_t r = { 0 };
    int dbm = 0;
    rssi_add(&r, -65, 0);
    CHECK(rssi_get(&r, 20 * 1000, &dbm) && dbm == -65);
    CHECK(!rssi_get(&r, 31 * 1000, &dbm));
}

static void test_due(void)
{
    rssi_report_t t = { 0 };
    CHECK(rssi_due(&t, false, 0, 0));    // told once, even that there is none
    CHECK(!rssi_due(&t, false, 0, RSSI_SELDOM_MS * 2));
    int64_t at = 1000;
    CHECK(rssi_due(&t, true, -54, at));    // heard: at once
    CHECK(!rssi_due(&t, true, -54, at + RSSI_SELDOM_MS));
    CHECK(!rssi_due(&t, true, -60, at + RSSI_SOON_MS - 1));
    CHECK(rssi_due(&t, true, -60, at + RSSI_SOON_MS));
    at += RSSI_SOON_MS;
    CHECK(!rssi_due(&t, true, -61, at + RSSI_SELDOM_MS - 1));
    CHECK(rssi_due(&t, true, -61, at + RSSI_SELDOM_MS));
    CHECK(rssi_due(&t, false, 0, at + RSSI_SELDOM_MS + 1));    // lost: at once
}

int main(void)
{
    test_average();
    test_silence();
    test_batteries_out();
    test_due();
    printf("All signal tests passed\n");
    return 0;
}
