// How strongly the flap, or the Wi-Fi, is received: the average of the last frames or readings,
// as one alone says little, and when that is worth telling again. Plain C without any ESP-IDF
// dependency, so it is also unit tested on the host (test/test_rssi.c).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define RSSI_SILENT_MS   (30 * 1000)        // six check-ins of the flap missed: no signal
#define RSSI_CHANGE_DB   3                  // a change told soon
#define RSSI_SOON_MS     (30 * 1000)
#define RSSI_SELDOM_MS   (5 * 60 * 1000)    // any other change

typedef struct {
    bool any;
    int32_t avg;            // dBm * 256
    int64_t heard_ms;
} rssi_t;

// A frame of the flap, received at dbm.
void rssi_add(rssi_t *r, int dbm, int64_t now_ms);
// The average, rounded. False without a frame in the last RSSI_SILENT_MS.
bool rssi_get(const rssi_t *r, int64_t now_ms, int *dbm);

typedef struct {
    bool told, valid;       // valid: a signal was told, rather than none
    int dbm;
    int64_t told_ms;
} rssi_report_t;

// Whether to tell what rssi_get gave (valid, dbm), which is then taken as told.
bool rssi_due(rssi_report_t *t, bool valid, int dbm, int64_t now_ms);
