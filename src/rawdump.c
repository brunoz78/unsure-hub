#include "rawdump.h"

#include <string.h>
#include <stdio.h>

void rawdump_add(rawdump_t *d, const char *tag, char role, const uint8_t *bytes, size_t len,
                  int64_t at)
{
    if (!bytes || !len) return;
    rawdump_frame_t *f = &d->frames[d->next];
    memset(f, 0, sizeof *f);
    // tags carry a trailing space, meant for the log; the stored tag does not
    char name[12];
    snprintf(name, sizeof name, "%s", tag ? tag : "");
    size_t nl = strlen(name);
    if (nl && name[nl - 1] == ' ') name[nl - 1] = '\0';
    snprintf(f->tag, sizeof f->tag, "%s", name);
    f->role = role;
    if (len > RAWDUMP_FRAME_MAX) len = RAWDUMP_FRAME_MAX;
    memcpy(f->bytes, bytes, len);
    f->len = (uint8_t)len;
    f->at = at;
    d->next = (uint8_t)((d->next + 1) % RAWDUMP_FRAMES);
    if (d->count < RAWDUMP_FRAMES) d->count++;
}

int rawdump_copy(const rawdump_t *d, rawdump_frame_t *out, int max)
{
    int n = d->count < max ? d->count : max;
    int start = d->count < RAWDUMP_FRAMES ? 0 : d->next;
    for (int i = 0; i < n; i++) out[i] = d->frames[(start + i) % RAWDUMP_FRAMES];
    return n;
}

void rawdump_clear(rawdump_t *d)
{
    memset(d, 0, sizeof *d);
}
