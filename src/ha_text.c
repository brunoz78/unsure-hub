#include "ha_text.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef struct { const char *english, *german; } pair_t;

// The lock and the access read as on the web page (LOCK_DE and ACCESS_DE in data/app.js).
static const pair_t LOCK[] = {
    { "Unlocked", "Entsperrt" }, { "Keep In", "Katzen eingesperrt" }, { "Keep Out", "Katzen ausgesperrt" },
    { "Locked", "Beidseitig gesperrt" }, { "Curfew", "Ausgangssperre" }, { "Unknown", "Unbekannt" }, { 0 },
};
static const pair_t ACCESS[] = {
    { "Unlocked", "Frei" }, { "Indoor only", "Nur Wohnung" }, { "Keep Out", "Nur hinaus" },
    { "Locked", "Gesperrt" }, { 0 },
};
static const pair_t LOCATION[] = { { "inside", "Drinnen" }, { "outside", "Draussen" }, { 0 } };
static const pair_t CURFEW[] = { { "locked", "Gesperrt" }, { "open", "Offen" }, { 0 } };
// The end of the text decides, and the last one matching: "in" comes before "looked in".
static const pair_t DIRECTION[] = {
    { "in", "kam herein" }, { "out", "ging hinaus" }, { "came in", "kam herein" }, { "went out", "ging hinaus" },
    { "tried to go out", "wollte hinaus" }, { "looked in", "schaute herein" },
    { "did not go out", "ging nicht hinaus" }, { "did not come in", "kam nicht herein" },
    { "did not go through", "ging nicht hindurch" }, { 0 },
};
static const pair_t *const MAPS[HA_TEXT_COUNT] = {
    [HA_TEXT_LOCK] = LOCK, [HA_TEXT_ACCESS] = ACCESS, [HA_TEXT_LOCATION] = LOCATION,
    [HA_TEXT_CURFEW] = CURFEW, [HA_TEXT_DIRECTION] = DIRECTION,
};

static const pair_t NAMES[] = {
    { "SureFlap Cat Flap", "SureFlap Katzenklappe" }, { "Cat", "Katze" },
    { "Lock", "Verriegelung" }, { "Lock state", "Stand der Verriegelung" }, { "Last event", "Letztes Ereignis" },
    { "Curfew", "Ausgangssperre" }, { "Curfew window", "Ausgangssperre Fenster" },
    { "Battery", "Batterie" }, { "Battery voltage", "Batteriespannung" },
    { "Signal strength", "Signalstärke" }, { "Wi-Fi signal of the hub", "WLAN-Signal des Hubs" },
    { "Set the clock", "Uhr stellen" }, { "Read the chips", "Chips lesen" },
    { "Location", "Aufenthaltsort" }, { "Access", "Recht" }, { "Indoor only", "Nur Wohnung" },
    // the detail of the curfew
    { "Pets kept in: they can come in, but not go out", "Katzen eingesperrt: Sie kommen herein, aber nicht hinaus" },
    { "No curfew", "Keine Ausgangssperre" }, { "Pets can go in and out", "Katzen können hinein und hinaus" }, { 0 },
};

static bool s_english;

void ha_text_english(bool english)
{
    s_english = english;
}

static const char *find(const pair_t *map, const char *english)
{
    for (const pair_t *p = map; !s_english && p->english; p++) {
        if (!strcmp(p->english, english)) return p->german;
    }
    return english;
}

const char *ha_text(ha_text_t map, const char *english)
{
    return find(MAPS[map], english);
}

const char *ha_name(const char *english)
{
    return find(NAMES, english);
}

// Appends to `out`; false once it is full.
static bool add(char *out, size_t len, size_t *used, const char *format, ...)
{
    if (*used >= len) return false;
    va_list args;
    va_start(args, format);
    int n = vsnprintf(out + *used, len - *used, format, args);
    va_end(args);
    if (n < 0) return false;
    *used += (size_t)n;
    return *used < len;
}

// A Jinja dictionary of the map: {'from':'to',...}
static bool add_map(char *out, size_t len, size_t *used, const pair_t *map, bool to_english)
{
    bool ok = add(out, len, used, "{");
    for (const pair_t *p = map; ok && p->english; p++) {
        ok = add(out, len, used, "%s'%s':'%s'", p == map ? "" : ",", to_english ? p->german : p->english,
                 to_english ? p->english : p->german);
    }
    return ok && add(out, len, used, "}");
}

static bool map_template(ha_text_t map, bool to_english, char *out, size_t len)
{
    size_t used = 0;
    return !s_english && add(out, len, &used, "{{ ") && add_map(out, len, &used, MAPS[map], to_english) &&
           add(out, len, &used, ".get(value, value) }}");
}

bool ha_state_template(ha_text_t map, char *out, size_t len)
{
    return map_template(map, false, out, len);
}

bool ha_command_template(ha_text_t map, char *out, size_t len)
{
    return map_template(map, true, out, len);
}

bool ha_event_template(char *out, size_t len)
{
    size_t used = 0;
    return !s_english && add(out, len, &used, "{%% set p = value.split(' \xc2\xb7 ') %%}{%% set n = namespace(t=p[0]) %%}{%% for e, d in ") &&
           add_map(out, len, &used, DIRECTION, false) &&
           add(out, len, &used, ".items() if p[0].endswith(' ' ~ e) %%}{%% set n.t = p[0][:-(e | length)] ~ d %%}"
               "{%% endfor %%}{{ ([n.t | replace('A pet ', 'Eine Katze ')] + p[1:]) | join(' \xc2\xb7 ') }}");
}
