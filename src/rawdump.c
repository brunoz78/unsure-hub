#include "rawdump.h"

#include <string.h>
#include <stdio.h>

int tag_is_routine(const char *tag, const char *routine_csv)
{
    if (!tag || !routine_csv) return 0;
    size_t tag_len = strlen(tag);
    while (tag_len && tag[tag_len - 1] == ' ') tag_len--;
    const char *p = routine_csv;
    while (*p) {
        const char *comma = strchr(p, ',');
        const char *end = comma ? comma : p + strlen(p);
        while (p < end && *p == ' ') p++;
        while (end > p && end[-1] == ' ') end--;
        if ((size_t)(end - p) == tag_len && !strncmp(p, tag, tag_len)) return 1;
        p = comma ? comma + 1 : end;
    }
    return 0;
}

void rawdump_add(rawdump_t *d, const char *tag, char role, const uint8_t *bytes, size_t len,
                  int64_t at, const char *routine_csv)
{
    if (!bytes || !len) return;
    // tags carry a trailing space, meant for the log; the stored tag does not
    char name[12];
    snprintf(name, sizeof name, "%s", tag ? tag : "");
    size_t nl = strlen(name);
    if (nl && name[nl - 1] == ' ') name[nl - 1] = '\0';
    if (tag_is_routine(name, routine_csv)) return;
    if (len > RAWDUMP_FRAME_MAX) len = RAWDUMP_FRAME_MAX;

    rawdump_frame_t *f = &d->frames[d->next];
    memset(f, 0, sizeof *f);
    snprintf(f->tag, sizeof f->tag, "%s", name);
    f->role = role;
    memcpy(f->bytes, bytes, len);
    f->len = (uint8_t)len;
    f->at = at;
    d->next = (uint8_t)((d->next + 1) % RAWDUMP_FRAMES);
    if (d->count < RAWDUMP_FRAMES) d->count++;
}

int rawdump_copy(const rawdump_t *d, rawdump_frame_t *out, int from, int max)
{
    if (from < 0) from = 0;
    int left = d->count - from;
    int n = left < max ? left : max;
    if (n <= 0) return 0;
    int start = (d->count < RAWDUMP_FRAMES ? 0 : d->next) + from;
    for (int i = 0; i < n; i++) out[i] = d->frames[(start + i) % RAWDUMP_FRAMES];
    return n;
}

void rawdump_clear(rawdump_t *d)
{
    memset(d, 0, sizeof *d);
}
