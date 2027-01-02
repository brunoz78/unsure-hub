// Recent debug lines, kept in memory for the status page.
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#define DEBUG_LOG_LINES 30
#define DEBUG_LOG_TEXT  280    // a tag and the longest frame (127 bytes) in hex

typedef struct {
    time_t time;       // of the last occurrence
    uint16_t count;    // repeated lines are merged
    char text[DEBUG_LOG_TEXT];
} debug_line_t;

// A snapshot of the ring: oldest line to read (0-based within the snapshot), how many lines
// it holds and the numbering of the oldest, lines being numbered from 0 since the start.
typedef struct {
    uint32_t first;
    int count;
    int start;
} debug_log_view_t;

// Records "<tag><detail>". The status page shows the lines without a password, the enciphered frames
// in them cut short (redact.h): no key in them.
void debug_log_add(const char *tag, const char *detail);
// Forgets the lines. The numbering of the next ones goes on.
void debug_log_clear(void);
// Takes a cheap snapshot of the ring (one line is copied per call below instead of the whole ring).
void debug_log_snapshot(debug_log_view_t *view);
// Copies line i of a snapshot into out. Returns false if i is outside the snapshot.
bool debug_log_read(const debug_log_view_t *view, int i, debug_line_t *out);
