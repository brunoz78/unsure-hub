// A plain circular buffer of the last RAWDUMP_FRAMES frames heard while listening, kept exactly
// as they arrived on the wire (no filtering by tag, no clearing on a session change): a raw dump
// of the other hub's own traffic with the flap, for the status page to show below the log.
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

// Keeps a frame, oldest dropped first once full.
void rawdump_add(rawdump_t *d, const char *tag, char role, const uint8_t *bytes, size_t len,
                  int64_t at);
// Copies up to max frames into out, oldest first. Returns how many.
int rawdump_copy(const rawdump_t *d, rawdump_frame_t *out, int max);
// Empties the ring.
void rawdump_clear(rawdump_t *d);
