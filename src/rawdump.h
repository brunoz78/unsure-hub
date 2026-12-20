// A plain circular buffer of the last RAWDUMP_FRAMES frames heard while listening, kept as they
// arrived on the wire (no clearing on a session change, unlike capture.c): a raw dump of the
// other hub's own traffic with the flap, for the status page to show below the log.
//
// The check-in cycle (online, mac-ack, txsleep...) repeats every few seconds and would otherwise
// fill the whole ring with that alone, crowding out the rarer frames (a key, a command) worth
// seeing: a tag in routine_csv (the configured hub_cfg_t.rawdump_routine, comma-separated) is
// never kept at all, at the point a frame is kept, not at display time, so a saved dump is never
// bigger than it needs to be either.
//
// Plain C without any ESP-IDF dependency, so it is also unit tested on the host
// (test/test_rawdump.c).
#pragma once

#include <stddef.h>
#include <stdint.h>

#define RAWDUMP_FRAMES     100
#define RAWDUMP_FRAME_MAX  127  // an 802.15.4 MAC payload is at most 127 bytes

typedef struct {
    char tag[12];     // without its trailing space, e.g. "txcmd"
    char role;        // 'H' (the other hub), 'F' (the flap) or '?'
    uint8_t bytes[RAWDUMP_FRAME_MAX];
    uint8_t len;
    int64_t at;
} rawdump_frame_t;

typedef struct {
    uint8_t count;    // frames ever kept, capped at RAWDUMP_FRAMES
    uint8_t next;     // slot the next frame overwrites
    rawdump_frame_t frames[RAWDUMP_FRAMES];
} rawdump_t;

// Whether tag is one of the comma-separated tags of routine_csv, spaces around a tag ignored,
// as is a trailing space on tag itself (log tags carry one, see hub_log_str). Used for the log's
// own ring too, which filters the same way.
int tag_is_routine(const char *tag, const char *routine_csv);
// Keeps a frame, oldest dropped first once full. routine_csv: see tag_is_routine.
void rawdump_add(rawdump_t *d, const char *tag, char role, const uint8_t *bytes, size_t len,
                  int64_t at, const char *routine_csv);
// Copies up to max frames into out, oldest first, starting at the from'th oldest. Returns how many.
int rawdump_copy(const rawdump_t *d, rawdump_frame_t *out, int from, int max);
// Empties the ring.
void rawdump_clear(rawdump_t *d);
