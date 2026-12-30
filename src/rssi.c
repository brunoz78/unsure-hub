#include "rssi.h"

#include <stdlib.h>

void rssi_add(rssi_t *r, int dbm, int64_t now_ms)
{
    int32_t value = dbm * 256;
    if (!r->any || now_ms - r->heard_ms > RSSI_SILENT_MS) r->avg = value;
    else r->avg += (value - r->avg) / 8;
    r->any = true;
    r->heard_ms = now_ms;
}

bool rssi_get(const rssi_t *r, int64_t now_ms, int *dbm)
{
    if (!r->any || now_ms - r->heard_ms > RSSI_SILENT_MS) return false;
    *dbm = (r->avg - 128) / 256;    // rounded; dBm are negative
    return true;
}

bool rssi_due(rssi_report_t *t, bool valid, int dbm, int64_t now_ms)
{
    if (t->told && t->valid == valid) {
        int change = valid ? abs(dbm - t->dbm) : 0;
        int64_t since = now_ms - t->told_ms;
        if (!change || since < (change >= RSSI_CHANGE_DB ? RSSI_SOON_MS : RSSI_SELDOM_MS)) return false;
    }
    *t = (rssi_report_t){ .told = true, .valid = valid, .dbm = dbm, .told_ms = now_ms };
    return true;
}
