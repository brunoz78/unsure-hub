#include "flap.h"

#include "surenet_key.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BIT_(i)      (1u << (i))
#define KEYS_4_9     (BIT_(4) | BIT_(5) | BIT_(6) | BIT_(7) | BIT_(8) | BIT_(9))
#define KEYS_SOLVE10 (KEYS_4_9 | BIT_(11))
#define KEYS_4_11    (KEYS_SOLVE10 | BIT_(10))

// A long report is a 6 byte header, records of 31 bytes and a checksum. Offsets within a
// record: 3..8 counter and time, 17..18 direction, 19..24 chip.
#define LONG_HEADER 6
#define LONG_RECORD 31

// states saved before the records or the hub curfew have the size up to them
_Static_assert(offsetof(flap_state_t, records) == offsetof(flap_state_t, chip_key) + sizeof(flap_chip_key_t),
               "the stored state changed");
_Static_assert(offsetof(flap_state_t, hub_curfew) ==
               offsetof(flap_state_t, records) + sizeof((flap_state_t){ 0 }.records),
               "the stored state changed");
_Static_assert(offsetof(flap_state_t, learnt) == offsetof(flap_state_t, hub_curfew) + 4, "the stored state changed");

static const char *LOCK_NAMES[FLAP_LOCK_COUNT] = { "Unlocked", "Keep In", "Keep Out", "Locked", "Curfew" };

static void flog(flap_t *f, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void assign_tick(flap_t *f, int64_t now_ms);
static void assign_on_report(flap_t *f, const uint8_t *b, size_t n, int64_t now_ms);
static bool assign_holds(const flap_t *f);
static void assign_auto_tick(flap_t *f, int64_t now_ms);

static void flog(flap_t *f, const char *fmt, ...)
{
    if (!f->ops.log) return;
    char msg[160];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    f->ops.log(f->ops.ctx, msg);
}

static void publish(flap_t *f, flap_pub_t what, int slot)
{
    if (f->ops.publish) f->ops.publish(f->ops.ctx, what, slot);
}

static int slot_of_number(const flap_t *f, const uint8_t number[FLAP_CHIP_LEN]);
static void set_number(flap_t *f, int slot, const uint8_t number[FLAP_CHIP_LEN]);

// ---- names, formatting and parsing ----

const char *flap_lock_name(int mode)
{
    return mode >= 0 && mode < FLAP_LOCK_COUNT ? LOCK_NAMES[mode] : "Unknown";
}

const char *flap_curfew_state_name(uint8_t code)
{
    return code == 1 ? "off" : code == 2 ? "on" : code == 3 ? "paused" : NULL;
}

static bool str_ieq(const char *a, const char *b)
{
    while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b)) { a++; b++; }
    return !*a && !*b;
}

int flap_lock_from_name(const char *name)
{
    for (int i = 0; i < FLAP_LOCK_COUNT; i++) {
        if (str_ieq(name, LOCK_NAMES[i])) return i;
    }
    return -1;
}

const char *flap_dir_name(int dir)
{
    switch (dir) {
    case FLAP_DIR_IN:        return "in";
    case FLAP_DIR_OUT:       return "out";
    case FLAP_DIR_TRIED_OUT: return "tried to go out";
    case FLAP_DIR_LOOKED_IN: return "looked in";
    case FLAP_DIR_STAYED_IN: return "did not go out";
    case FLAP_DIR_STAYED_OUT: return "did not come in";
    default:                 return "did not go through";
    }
}

const char *flap_location_name(int location)
{
    switch (location) {
    case FLAP_LOC_INSIDE:  return "inside";
    case FLAP_LOC_OUTSIDE: return "outside";
    default:               return "unknown";
    }
}

int flap_location_from_name(const char *name)
{
    if (str_ieq(name, flap_location_name(FLAP_LOC_INSIDE))) return FLAP_LOC_INSIDE;
    if (str_ieq(name, flap_location_name(FLAP_LOC_OUTSIDE))) return FLAP_LOC_OUTSIDE;
    return -1;
}

bool flap_pet_known(const flap_t *f, int slot)
{
    return slot >= 1 && slot <= FLAP_MAX_PETS &&
           (f->cfg.pets[slot - 1][0] || (f->cfg.numbered & BIT_(slot - 1)) ||
            f->st.location[slot - 1] != FLAP_LOC_UNKNOWN);
}

void flap_pet_name(const flap_t *f, int slot, char *out, size_t len)
{
    if (slot <= 0) snprintf(out, len, "unknown");
    else if (slot <= FLAP_MAX_PETS && f->cfg.pets[slot - 1][0]) snprintf(out, len, "%s", f->cfg.pets[slot - 1]);
    else snprintf(out, len, "Pet %d", slot);
}

// Forgets a pet: its name, chip number and location.
static void erase_pet(flap_t *f, int slot)
{
    memset(f->cfg.pets[slot - 1], 0, FLAP_NAME_LEN);
    f->cfg.numbered &= (uint8_t)~BIT_(slot - 1);
    memset(f->cfg.numbers[slot - 1], 0, FLAP_CHIP_LEN);
    f->st.location[slot - 1] = FLAP_LOC_UNKNOWN;
    f->st.since[slot - 1][0] = '\0';
    if (f->pending_pet == slot) f->pending_pet = 0;    // its access is no longer followed
    f->waiting.access[slot - 1] = 0;
    f->dirty = true;
}

bool flap_rename_pet(flap_t *f, int slot, const char *name)
{
    if (slot < 1 || slot > FLAP_MAX_PETS) return false;
    while (*name == ' ') name++;
    size_t n = strlen(name);
    while (n && name[n - 1] == ' ') n--;
    if (!n) {
        erase_pet(f, slot);
        f->cfg_dirty = true;
        flog(f, "Pet %d is forgotten", slot);
        return true;
    }
    if (n >= FLAP_NAME_LEN) return false;
    for (size_t i = 0; i < n; i++) {
        // the comma separates the entries of the stored pet list
        if ((unsigned char)name[i] < 0x20 || name[i] == ',') return false;
    }
    char fallback[8];
    snprintf(fallback, sizeof fallback, "Pet %d", slot);
    if (n == strlen(fallback) && !memcmp(name, fallback, n)) n = 0;
    memmove(f->cfg.pets[slot - 1], name, n);
    memset(f->cfg.pets[slot - 1] + n, 0, FLAP_NAME_LEN - n);
    f->cfg_dirty = true;
    flog(f, "Pet %d is now named '%s'", slot, n ? f->cfg.pets[slot - 1] : fallback);
    return true;
}

void flap_format_pets(const flap_cfg_t *cfg, char *out, size_t len)
{
    size_t used = 0;
    if (len) out[0] = '\0';
    for (int i = 0; i < FLAP_MAX_PETS && used < len; i++) {
        if (!cfg->pets[i][0]) continue;
        used += (size_t)snprintf(out + used, len - used, "%s%d:%s", used ? "," : "", i + 1, cfg->pets[i]);
    }
}

void flap_format_event(const flap_t *f, const flap_event_t *ev, char *out, size_t len)
{
    char base[64];
    if (ev->slot == 0) {
        snprintf(base, sizeof base, "A pet %s",
                 ev->dir == FLAP_DIR_IN ? "came in" : ev->dir == FLAP_DIR_OUT ? "went out" : flap_dir_name(ev->dir));
    } else {
        char pet[FLAP_NAME_LEN];
        flap_pet_name(f, ev->slot, pet, sizeof pet);
        snprintf(base, sizeof base, "%s %s", pet, flap_dir_name(ev->dir));
    }
    if (ev->time[0]) snprintf(out, len, "%s \xc2\xb7 %.5s", base, ev->time);
    else snprintf(out, len, "%s", base);
}

double flap_battery_volts(const flap_t *f)
{
    // a flap using records gives millivolts, another one V = 2.1075 + adc * 0.0225
    double volts = f->st.battery_mv ? f->st.battery_mv / 1000.0 : 2.1075 + f->st.battery.adc * 0.0225;
    // correctly rounded to 2 decimals
    char text[16];
    snprintf(text, sizeof text, "%.2f", volts);
    return strtod(text, NULL);
}

int flap_battery_pct(const flap_t *f)
{
    double v = flap_battery_volts(f);
    // NiMH cells stay near 1.2 V for most of their charge, then drop quickly: per cell,
    // 1.35 V = 100 % ... 1.10 V = 0 % (lower over-discharges them), linear between the points
    static const double NIMH[][2] = {
        { 1.10, 0 }, { 1.12, 10 }, { 1.18, 25 }, { 1.21, 45 }, { 1.24, 65 }, { 1.28, 85 }, { 1.35, 100 },
    };
    int cells = f->cfg.battery_type == FLAP_BATT_NIMH5 ? 5 : f->cfg.battery_type == FLAP_BATT_NIMH4 ? 4 : 0;
    if (!cells) {
        // alkaline: 4.4 V = 0 %, 6.0 V = 100 %
        double pct = nearbyint((v - 4.4) / 1.6 * 100.0);
        return pct < 0 ? 0 : pct > 100 ? 100 : (int)pct;
    }
    double cell = v / cells;
    const int points = (int)(sizeof NIMH / sizeof NIMH[0]);
    if (cell <= NIMH[0][0]) return 0;
    for (int i = 1; i < points; i++) {
        if (cell <= NIMH[i][0]) {
            double pct = NIMH[i - 1][1] + (NIMH[i][1] - NIMH[i - 1][1]) * (cell - NIMH[i - 1][0]) /
                         (NIMH[i][0] - NIMH[i - 1][0]);
            return (int)nearbyint(pct);
        }
    }
    return 100;
}

bool flap_parse_hhmm(const char *s, uint16_t *minutes)
{
    int h, m;
    char extra;
    if (sscanf(s, "%d:%d%c", &h, &m, &extra) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return false;
    *minutes = (uint16_t)(h * 60 + m);
    return true;
}

bool flap_parse_pets(const char *spec, char pets[FLAP_MAX_PETS][FLAP_NAME_LEN])
{
    memset(pets, 0, FLAP_MAX_PETS * FLAP_NAME_LEN);
    const char *p = spec;
    while (*p) {
        while (*p == ' ' || *p == ',') p++;
        if (!*p) break;
        int slot = 0, digits = 0;
        while (isdigit((unsigned char)*p) && digits < 3) { slot = slot * 10 + (*p++ - '0'); digits++; }
        while (*p == ' ') p++;
        if (!digits || slot < 1 || slot > FLAP_MAX_PETS || *p != ':') return false;
        p++;
        while (*p == ' ') p++;
        size_t n = strcspn(p, ",");
        const char *next = p + n;
        while (n && p[n - 1] == ' ') n--;
        if (!n || n >= FLAP_NAME_LEN) return false;
        memcpy(pets[slot - 1], p, n);
        pets[slot - 1][n] = '\0';
        p = next;
    }
    return true;
}

// A chip number as 6 bytes, the form of the long reports before encryption: for 15 digits,
// country * 2^38 + number, little endian; for 10 hexadecimal digits, 5 bytes and a zero.
static bool parse_chip(const char *s, size_t len, uint8_t out[FLAP_CHIP_LEN])
{
    char d[FLAP_CHIP_TEXT];
    size_t n = 0;
    for (size_t i = 0; i < len; i++) {
        if (s[i] == ' ' || s[i] == '.' || s[i] == '-') continue;
        if (!isxdigit((unsigned char)s[i]) || n >= sizeof d - 1) return false;
        d[n++] = s[i];
    }
    d[n] = '\0';
    memset(out, 0, FLAP_CHIP_LEN);
    if (n == 10) {
        for (int i = 0; i < 5; i++) {
            char byte[3] = { d[2 * i], d[2 * i + 1], '\0' };
            out[i] = (uint8_t)strtoul(byte, NULL, 16);
        }
    } else if (n == 15) {
        uint64_t country = 0, number = 0;
        for (size_t i = 0; i < n; i++) {
            if (!isdigit((unsigned char)d[i])) return false;
            if (i < 3) country = country * 10 + (uint64_t)(d[i] - '0');
            else number = number * 10 + (uint64_t)(d[i] - '0');
        }
        if (number >> 38) return false;
        uint64_t value = country << 38 | number;
        for (int i = 0; i < FLAP_CHIP_LEN; i++) out[i] = (uint8_t)(value >> (8 * i));
    } else {
        return false;
    }
    static const uint8_t none[FLAP_CHIP_LEN];    // all zero means "no chip"
    return memcmp(out, none, FLAP_CHIP_LEN) != 0;
}

bool flap_parse_chips(const char *spec, flap_cfg_t *cfg)
{
    memset(cfg->numbers, 0, sizeof cfg->numbers);
    cfg->numbered = 0;
    const char *p = spec;
    while (*p) {
        while (*p == ' ' || *p == ',') p++;
        if (!*p) break;
        int slot = 0, digits = 0;
        while (isdigit((unsigned char)*p) && digits < 3) { slot = slot * 10 + (*p++ - '0'); digits++; }
        while (*p == ' ') p++;
        if (!digits || slot < 1 || slot > FLAP_MAX_PETS || *p != ':') return false;
        p++;
        size_t n = strcspn(p, ",");
        if (!parse_chip(p, n, cfg->numbers[slot - 1])) return false;
        for (int i = 0; i < FLAP_MAX_PETS; i++) {    // a chip belongs to one pet
            if (i != slot - 1 && (cfg->numbered & BIT_(i)) &&
                !memcmp(cfg->numbers[i], cfg->numbers[slot - 1], FLAP_CHIP_LEN)) return false;
        }
        cfg->numbered |= (uint8_t)BIT_(slot - 1);
        p += n;
    }
    return true;
}

void flap_format_chip(const uint8_t number[FLAP_CHIP_LEN], char out[FLAP_CHIP_TEXT])
{
    uint64_t value = 0;
    for (int i = 0; i < FLAP_CHIP_LEN; i++) value |= (uint64_t)number[i] << (8 * i);
    unsigned country = (unsigned)(value >> 38);
    uint64_t id = value & ((1ULL << 38) - 1);
    // the last byte of a microchip number holds the country code, other tags leave it empty
    if (number[5] && country < 1000) {
        snprintf(out, FLAP_CHIP_TEXT, "%03u%012llu", country % 1000u, (unsigned long long)(id % 1000000000000ULL));
    } else {
        snprintf(out, FLAP_CHIP_TEXT, "%02x%02x%02x%02x%02x",
                 number[0], number[1], number[2], number[3], number[4]);
    }
}

bool flap_parse_chip(const char *text, uint8_t number[FLAP_CHIP_LEN])
{
    return parse_chip(text, strlen(text), number);
}

void flap_format_chips(const flap_cfg_t *cfg, char *out, size_t len)
{
    size_t used = 0;
    if (len) out[0] = '\0';
    for (int i = 0; i < FLAP_MAX_PETS && used < len; i++) {
        if (!(cfg->numbered & BIT_(i))) continue;
        char text[FLAP_CHIP_TEXT];
        flap_format_chip(cfg->numbers[i], text);
        used += (size_t)snprintf(out + used, len - used, "%s%d:%s", used ? "," : "", i + 1, text);
    }
}

uint16_t flap_country_number(const char *alpha2)
{
    static const struct { char code[3]; uint16_t number; } COUNTRIES[] = {
        { "AT", 40 }, { "AU", 36 }, { "BE", 56 }, { "BG", 100 }, { "CA", 124 }, { "CH", 756 }, { "CY", 196 },
        { "CZ", 203 }, { "DE", 276 }, { "DK", 208 }, { "EE", 233 }, { "ES", 724 }, { "FI", 246 }, { "FR", 250 },
        { "GB", 826 }, { "GR", 300 }, { "HR", 191 }, { "HU", 348 }, { "IE", 372 }, { "IS", 352 }, { "IT", 380 },
        { "JP", 392 }, { "LI", 438 }, { "LT", 440 }, { "LU", 442 }, { "LV", 428 }, { "MT", 470 }, { "NL", 528 },
        { "NO", 578 }, { "NZ", 554 }, { "PL", 616 }, { "PT", 620 }, { "RO", 642 }, { "SE", 752 }, { "SI", 705 },
        { "SK", 703 }, { "US", 840 },
    };
    for (size_t i = 0; i < sizeof COUNTRIES / sizeof COUNTRIES[0]; i++) {
        if (str_ieq(alpha2, COUNTRIES[i].code)) return COUNTRIES[i].number;
    }
    return 0;
}

// ---- curfew ----

void flap_curfew_window(const flap_t *f, uint16_t *lock_min, uint16_t *unlock_min)
{
    // the curfew of a flap using records is that of the hub, kept in the times of cfg
    bool own = f->st.curfew.valid && !f->st.records.key.valid;
    *lock_min = own ? f->st.curfew.lock_min : f->cfg.fallback_lock_min;
    *unlock_min = own ? f->st.curfew.unlock_min : f->cfg.fallback_unlock_min;
}

void flap_set_curfew_times(flap_t *f, uint16_t lock_min, uint16_t unlock_min)
{
    if (lock_min >= 24 * 60 || unlock_min >= 24 * 60) return;
    // the same time twice is a window never in: only for the hub applying the curfew to a flap using records
    if (lock_min == unlock_min && !f->st.records.key.valid) return;
    f->cfg.fallback_lock_min = lock_min;
    f->cfg.fallback_unlock_min = unlock_min;
    f->cfg_dirty = true;
    f->curfew_retry_ms = 0;    // the hub curfew follows at once
    flog(f, "CURFEW times %02u:%02u - %02u:%02u", lock_min / 60u, lock_min % 60u, unlock_min / 60u,
         unlock_min % 60u);
    publish(f, FLAP_PUB_ALL, 0);
}

static bool in_window(uint16_t lo, uint16_t hi, uint16_t now)
{
    return lo > hi ? (now >= lo || now < hi) : (now >= lo && now < hi);
}

// Whether one of the other windows of the hub holds the time.
static bool in_extra_windows(const flap_t *f, uint16_t now)
{
    for (int i = 0; i < FLAP_CURFEW_EXTRA; i++) {
        if (f->cfg.extra[i].on && in_window(f->cfg.extra[i].lock_min, f->cfg.extra[i].unlock_min, now)) return true;
    }
    return false;
}

void flap_format_curfew_extra(const flap_cfg_t *cfg, char *out, size_t size)
{
    size_t n = 0;
    out[0] = '\0';
    for (int i = 0; i < FLAP_CURFEW_EXTRA && n + 1 < size; i++) {
        int k = 0;
        if (cfg->extra[i].on) {
            k = snprintf(out + n, size - n, "%02u:%02u-%02u:%02u", cfg->extra[i].lock_min / 60u,
                         cfg->extra[i].lock_min % 60u, cfg->extra[i].unlock_min / 60u, cfg->extra[i].unlock_min % 60u);
        }
        if (k < 0 || (size_t)k >= size - n) return;
        n += (size_t)k;
        if (i + 1 < FLAP_CURFEW_EXTRA && n + 1 < size) {
            out[n++] = ',';
            out[n] = '\0';
        }
    }
}

bool flap_parse_curfew_extra(const char *spec, flap_cfg_t *cfg)
{
    typeof(cfg->extra) got;
    memset(got, 0, sizeof got);
    const char *p = spec;
    for (int i = 0; i < FLAP_CURFEW_EXTRA; i++) {
        const char *end = strchr(p, ',');
        size_t len = end ? (size_t)(end - p) : strlen(p);
        if (len) {
            // HH:MM-HH:MM
            char a[6], b[6];
            if (len != 11 || p[5] != '-') return false;
            memcpy(a, p, 5);
            a[5] = '\0';
            memcpy(b, p + 6, 5);
            b[5] = '\0';
            uint16_t lo, hi;
            if (!flap_parse_hhmm(a, &lo) || !flap_parse_hhmm(b, &hi)) return false;
            got[i].lock_min = lo;
            got[i].unlock_min = hi;
            got[i].on = true;
        }
        if (!end) {
            p += len;
            if (i + 1 < FLAP_CURFEW_EXTRA) return false;    // fewer entries than windows
        } else {
            if (i + 1 == FLAP_CURFEW_EXTRA) return false;   // more entries than windows
            p = end + 1;
        }
    }
    memcpy(cfg->extra, got, sizeof got);
    return true;
}

void flap_format_curfew_held(const flap_cfg_t *cfg, char out[FLAP_CURFEW_HELD_TEXT])
{
    size_t n = 0;
    out[0] = '\0';
    if (!cfg->held_known) return;
    for (int i = 0; i < FLAP_CURFEW_HELD; i++) {
        if (i) out[n++] = ',';
        out[n] = '\0';
        if (!cfg->held[i].used) continue;
        char from[6], to[6];
        flap_format_hhmm(cfg->held[i].lock_min, from);
        flap_format_hhmm(cfg->held[i].unlock_min, to);
        n += (size_t)snprintf(out + n, FLAP_CURFEW_HELD_TEXT - n, "%s-%s%c", from, to, cfg->held[i].on ? '+' : '-');
    }
}

bool flap_parse_curfew_held(const char *spec, flap_cfg_t *cfg)
{
    typeof(cfg->held) got;
    memset(got, 0, sizeof got);
    bool known = spec[0] != '\0';
    for (int i = 0; known && i < FLAP_CURFEW_HELD; i++) {
        size_t len = strcspn(spec, ",");
        if (len) {
            char from[6] = "", to[6] = "";
            if (len != 12 || spec[5] != '-' || (spec[11] != '+' && spec[11] != '-')) return false;
            memcpy(from, spec, 5);
            memcpy(to, spec + 6, 5);
            if (!flap_parse_hhmm(from, &got[i].lock_min) || !flap_parse_hhmm(to, &got[i].unlock_min)) return false;
            got[i].used = true;
            got[i].on = spec[11] == '+';
        }
        spec += len;
        if ((i + 1 < FLAP_CURFEW_HELD) != (*spec == ',')) return false;
        if (*spec) spec++;
    }
    memcpy(cfg->held, got, sizeof got);
    cfg->held_known = known;
    return true;
}

void flap_format_hhmm(unsigned minutes, char out[6])
{
    snprintf(out, 6, "%02u:%02u", minutes / 60u % 24u, minutes % 60u);
}

void flap_format_curfew_window(const flap_cfg_t *cfg, int n, char *out, size_t size)
{
    uint16_t lo = cfg->fallback_lock_min, hi = cfg->fallback_unlock_min;
    out[0] = '\0';
    if (n < 0 || n > FLAP_CURFEW_EXTRA) return;
    if (n == 0 && lo == hi) return;      // the first window may be empty
    if (n > 0) {
        if (!cfg->extra[n - 1].on) return;
        lo = cfg->extra[n - 1].lock_min;
        hi = cfg->extra[n - 1].unlock_min;
    }
    snprintf(out, size, "%02u:%02u-%02u:%02u", lo / 60u, lo % 60u, hi / 60u, hi % 60u);
}

bool flap_set_curfew_window(flap_t *f, int n, const char *text)
{
    if (n < 0 || n > FLAP_CURFEW_EXTRA) return false;
    // the text of one window is that of a list of windows with one entry
    flap_cfg_t probe;
    memset(&probe, 0, sizeof probe);
    uint16_t lo = 0, hi = 0;
    bool on = text[0] != '\0';
    if (on) {
        char a[6], b[6];
        if (strlen(text) != 11 || text[5] != '-') return false;
        memcpy(a, text, 5);
        a[5] = '\0';
        memcpy(b, text + 6, 5);
        b[5] = '\0';
        if (!flap_parse_hhmm(a, &lo) || !flap_parse_hhmm(b, &hi)) return false;
    }
    if (n == 0) {
        // empty: no first window, only for a flap using records, which has the others
        if (!on && !f->st.records.key.valid) return false;
        flap_set_curfew_times(f, lo, hi);
        return true;
    }
    f->cfg.extra[n - 1].lock_min = lo;
    f->cfg.extra[n - 1].unlock_min = hi;
    f->cfg.extra[n - 1].on = on;
    f->cfg_dirty = true;
    f->curfew_retry_ms = 0;    // the hub curfew follows at once
    flog(f, "CURFEW window %d: %s", n + 1, on ? text : "not used");
    publish(f, FLAP_PUB_ALL, 0);
    return true;
}

bool flap_set_curfew_extra(flap_t *f, const char *spec)
{
    if (!flap_parse_curfew_extra(spec, &f->cfg)) return false;
    f->cfg_dirty = true;
    f->curfew_retry_ms = 0;    // the hub curfew follows at once
    char text[48];
    flap_format_curfew_extra(&f->cfg, text, sizeof text);
    flog(f, "CURFEW more windows: %s", text[0] ? text : "none");
    publish(f, FLAP_PUB_ALL, 0);
    return true;
}

bool flap_in_curfew(const flap_t *f, flap_time_t t)
{
    // a flap using records has no curfew but that of the hub
    if (f->st.records.key.valid && !f->st.hub_curfew) return false;
    if (f->st.flap_curfew != FLAP_CURFEW_UNKNOWN) return f->st.flap_curfew == FLAP_CURFEW_LOCKED;
    if (!t.valid) return false;
    uint16_t lo, hi, now = (uint16_t)(t.hour * 60 + t.min);
    flap_curfew_window(f, &lo, &hi);
    return in_window(lo, hi, now) || (f->st.records.key.valid && in_extra_windows(f, now));
}

// ---- init and session key ----

bool flap_state_size_ok(size_t size)
{
    // the state only grows at its end: one size per earlier layout
    return size == sizeof(flap_state_t) ||
           size == offsetof(flap_state_t, deep_master) ||    // before the assigned master was kept
           size == offsetof(flap_state_t, learnt) + FLAP_LEARNT_KEYS_V1 * sizeof(rec_key_t) ||
           size == offsetof(flap_state_t, learnt) ||
           size == offsetof(flap_state_t, hub_curfew) ||
           size == offsetof(flap_state_t, records) || size == offsetof(flap_state_t, chip_key);
}

void flap_init(flap_t *f, const flap_cfg_t *cfg, const flap_ops_t *ops, const flap_state_t *saved)
{
    memset(f, 0, sizeof *f);
    f->cfg = *cfg;
    f->ops = *ops;
    if (saved && saved->version == FLAP_STATE_VERSION) {
        f->st = *saved;
        // keys an earlier version dropped by mistake (a passage more than 4 h 40 after the one
        // before): only marked, their bytes still there. Checked against a report before use
        for (unsigned i = 0; i < FLAP_LEARNT_KEYS; i++) {
            rec_key_t *k = &f->st.learnt[i];
            if (!k->valid && (k->hdr[0] || k->hdr[1])) k->valid = 1;
        }
        // the hub no longer applies a curfew by radio to a flap using records (it keeps its curfew
        // in its own memory); retire any stored flag so a saved one cannot switch the old path on
        f->st.hub_curfew = 0;
        // rebuild the deep key from the saved master of the assigned session, so a records flap's
        // curfew windows decode again after a restart (the deep key itself is never saved); only
        // while the saved master still belongs to the current command key's session
        if (f->st.deep_master_valid && f->st.records.key.valid &&
            f->st.records.key.hdr[0] == f->st.deep_master_hdr[0] &&
            f->st.records.key.hdr[1] == f->st.deep_master_hdr[1]) {
            rec_deep_key_from_master(&f->deep.key, f->st.deep_master, f->st.deep_master_hdr,
                                     f->st.deep_master_raw5);
            f->deep.type = 0;
            snprintf(f->deep.status, sizeof f->deep.status,
                     "aus dem gespeicherten Schlüssel wiederhergestellt");
        }
    } else {
        f->st.version = FLAP_STATE_VERSION;
        f->st.active = -1;
        f->st.lock_mode = FLAP_LOCK_UNKNOWN;
    }
    f->last24_dir = -1;
    f->ks.ci_min = f->ks.edge_min = -1;
    f->pending_target = -1;
    f->curfew_sent = f->curfew_applied = -1;    // applied again after a restart
    snprintf(f->cmd_status, sizeof f->cmd_status, "idle");
}

bool flap_key_verified(const flap_t *f)
{
    return f->st.active >= 0 && f->st.sessions[f->st.active].verified;
}

void flap_sync_key(flap_t *f)
{
    if (f->st.active < 0) return;
    const flap_session_t *s = &f->st.sessions[f->st.active];
    if (!s->has_chk12 || (s->known & KEYS_4_11) != KEYS_4_11) return;
    if (!s->verified) {
        flog(f, "Holding key for session %02x%02x until clock key is verified across an even and odd hour",
             s->hdr[0], s->hdr[1]);
        return;
    }
    if (f->ops.set_key) f->ops.set_key(f->ops.ctx, s->hdr, &s->k[4], s->chk12);
}

static void set_k(flap_session_t *s, int i, uint8_t v)
{
    s->k[i] = v;
    s->known |= BIT_(i);
}

static bool has_k(const flap_session_t *s, int i)
{
    return (s->known & BIT_(i)) != 0;
}

// Solve k[10] from XOR(plain[4..11]) == 0x2C. Returns true if it changed.
static bool solve_k10(flap_session_t *s)
{
    if (!s->has_chk12 || (s->known & KEYS_SOLVE10) != KEYS_SOLVE10) return false;
    uint8_t x = s->chk12 ^ 0x2C;
    for (int i = 4; i <= 11; i++) {
        if (i != 10) x ^= s->k[i];
    }
    if (has_k(s, 10) && s->k[10] == x) return false;
    set_k(s, 10, x);
    return true;
}

// With a flap clock off by o hours, the key learned at hour h differs from the real one by
// h ^ ((h + o) % 24). The observations (all giving the same k[11]) rule an offset out when
// this difference is not the same for all of them.
static bool hours_prove_clock(uint32_t hours)
{
    for (unsigned o = 1; o < 24; o++) {
        int first = -1;
        bool explains_all = true;
        for (unsigned h = 0; h < 24 && explains_all; h++) {
            if (!(hours & BIT_(h))) continue;
            int diff = (int)(h ^ ((h + o) % 24));
            if (first < 0) first = diff;
            else explains_all = diff == first;
        }
        if (explains_all) return false;
    }
    return true;
}

static bool session_proven(const flap_session_t *s)
{
    return s->verified && hours_prove_clock(s->hours);
}

bool flap_key_proven(const flap_t *f)
{
    return f->st.active >= 0 && session_proven(&f->st.sessions[f->st.active]);
}

// Learn or cross-check k[11]/k[12] from a frame whose bytes 11..12 are HH:MM. Frames near
// the top of the hour are skipped (clock drift). The key is marked verified once k[11]
// agrees across an even and an odd hour, which detects any odd hour offset; observations
// go on afterwards until every offset is ruled out (session_proven).
static bool observe_clock_key(flap_t *f, flap_session_t *s, uint8_t b11, uint8_t b12, flap_time_t t)
{
    if (!t.valid || t.min < 2 || t.min >= 58) return false;
    uint8_t k11 = b11 ^ t.hour, k12 = b12 ^ t.min;
    if (!has_k(s, 11)) {
        set_k(s, 11, k11);
        set_k(s, 12, k12);
        s->hours = BIT_(t.hour);
        s->verified = false;
        return true;
    }
    if (s->k[11] == k11) {
        bool changed = !(s->hours & BIT_(t.hour));
        s->hours |= BIT_(t.hour);
        bool even = (s->hours & 0x555555u) != 0, odd = (s->hours & 0xAAAAAAu) != 0;
        if (!s->verified && even && odd) {
            s->verified = true;
            changed = true;
            flog(f, "Verified session %02x%02x clock key", s->hdr[0], s->hdr[1]);
        }
        return changed;
    }
    if (session_proven(s)) {
        f->clock.flap_wrong = true;     // the key is right, so the flap clock is not
        return false;
    }
    if (s->verified) {
        // close to the top of the hour a mismatch may only be drift
        if (t.min < 10 || t.min >= 50) return false;
        if (f->ops.revoke_key) f->ops.revoke_key(f->ops.ctx);
    }
    flog(f, "WARNING: session %02x%02x clock key mismatch at %02u:%02u - refusing writes until verified "
            "(check the time zone and the flap clock)", s->hdr[0], s->hdr[1], t.hour, t.min);
    set_k(s, 11, k11);
    set_k(s, 12, k12);
    s->hours = BIT_(t.hour);
    s->verified = false;
    solve_k10(s);
    return true;
}

static int find_session(flap_t *f, const uint8_t *hdr)
{
    for (int i = 0; i < FLAP_MAX_SESSIONS; i++) {
        const flap_session_t *s = &f->st.sessions[i];
        if (s->used && s->hdr[0] == hdr[0] && s->hdr[1] == hdr[1]) return i;
    }
    int i = f->st.next_session % FLAP_MAX_SESSIONS;
    if (i == f->st.active) i = (i + 1) % FLAP_MAX_SESSIONS;
    f->st.next_session = (uint8_t)((i + 1) % FLAP_MAX_SESSIONS);
    flap_session_t *s = &f->st.sessions[i];
    memset(s, 0, sizeof *s);
    s->used = true;
    s->hdr[0] = hdr[0];
    s->hdr[1] = hdr[1];
    return i;
}

// Returns the session once k[4..9] are all known, NULL otherwise.
static flap_session_t *learn_key(flap_t *f, const uint8_t *b, size_t n, flap_time_t t)
{
    int idx = find_session(f, b + 2);
    flap_session_t *s = &f->st.sessions[idx];
    bool changed = false;
    if (!has_k(s, 4)) {
        set_k(s, 4, b[4] ^ (uint8_t)(n - 2));
        set_k(s, 5, b[5] ^ 0x84);
        set_k(s, 8, b[8]);
        changed = true;
    }
    if (n == 24) {
        // movement trigger: always reg 1024 (0x0400), rlen 13, byte 11 = HH, byte 12 = MM
        const int idxs[] = { 6, 7, 9 };
        const uint8_t plain[] = { 0x04, 0x00, 13 };
        for (int j = 0; j < 3; j++) {
            if (!has_k(s, idxs[j])) {
                set_k(s, idxs[j], b[idxs[j]] ^ plain[j]);
                changed = true;
            }
        }
        if (observe_clock_key(f, s, b[11], b[12], t)) changed = true;
    }
    if (n == 12) {
        uint8_t x = 0;
        for (int i = 4; i < 12; i++) x ^= b[i];
        if (!s->has_chk12 || s->chk12 != x) {
            s->has_chk12 = true;
            s->chk12 = x;
            changed = true;
        }
    }
    // cross-check k[11] against reg 33 (hourly battery + clock)
    if ((n == 14 || n == 16) && has_k(s, 6) && has_k(s, 7) && has_k(s, 9)) {
        unsigned reg = ((b[6] ^ s->k[6]) << 8) | (b[7] ^ s->k[7]);
        unsigned rlen = b[9] ^ s->k[9];
        if (reg == 33 && (rlen == 3 || rlen == 5)) {
            // the high bit of the minute byte is not part of the time
            uint8_t b12 = has_k(s, 12) ? (uint8_t)(((b[12] ^ s->k[12]) & 0x7F) ^ s->k[12]) : b[12];
            if (observe_clock_key(f, s, b[11], b12, t)) changed = true;
        }
    }
    if (solve_k10(s)) changed = true;
    if (changed || f->st.active != idx) {
        f->st.active = (int8_t)idx;
        f->dirty = true;
        flog(f, "Session %02x%02x: keys=0x%04x chk12=%s verified=%d", s->hdr[0], s->hdr[1],
             (unsigned)s->known, s->has_chk12 ? "yes" : "no", s->verified);
        flap_sync_key(f);
    }
    return (s->known & KEYS_4_9) == KEYS_4_9 ? s : NULL;
}

// ---- lock commands ----

static void fail_cmd(flap_t *f, const char *reason, int target)
{
    int tgt = target >= 0 ? target : f->pending_target;
    const char *name = tgt >= 0 ? flap_lock_name(tgt) : "unknown";
    f->pending_target = -1;
    snprintf(f->cmd_status, sizeof f->cmd_status, "failed: %s", reason);
    snprintf(f->failure.lock, sizeof f->failure.lock, "%s", reason);
    f->failure.lock_was = f->st.lock_mode;
    flog(f, "LOCK COMMAND FAILED (%s): %s - flap remains %s", name, reason, flap_lock_name(f->st.lock_mode));
    if (f->ops.command_failed) f->ops.command_failed(f->ops.ctx, name, reason);
    publish(f, FLAP_PUB_LOCK, 0);
}

// A request that has to wait: the status stays that of the command in flight, if it has one.
static void show_waiting(flap_t *f, const char *why)
{
    if (f->pending_target >= 0 || f->pending_pet) return;
    snprintf(f->cmd_status, sizeof f->cmd_status, "%s", why);
    publish(f, FLAP_PUB_LOCK, 0);
}

// Reports a command that was not sent: one already on its way keeps being followed.
static void reject_cmd(flap_t *f, const char *reason, int target)
{
    int pending = f->pending_target;
    fail_cmd(f, reason, target);
    f->pending_target = pending;
}

// ---- settings of a flap using records ----

// compared by address: the request may be sent later
static const char BUSY[] = "another command is waiting";
#define NO_KEY "the flap has a new session: capture its key in listening mode"
#define CURFEW_ONBOARD "a flap using records keeps its curfew in its own memory, written there directly"

// The value of such a flap for a lock mode, 0 if it cannot be set to it yet.
static uint8_t lock_value(int mode)
{
    switch (mode) {
    case FLAP_LOCK_UNLOCKED: return REC_UNLOCKED;
    case FLAP_LOCK_KEEP_IN:  return REC_KEEP_IN;
    case FLAP_LOCK_KEEP_OUT: return REC_KEEP_OUT;
    case FLAP_LOCK_LOCKED:   return REC_LOCKED;
    default:                 return 0;
    }
}

static int lock_of_value(uint8_t value)
{
    for (int mode = 0; mode < FLAP_LOCK_COUNT; mode++) {
        if (value && lock_value(mode) == value) return mode;
    }
    return -1;
}

bool flap_command_key_ready(const flap_t *f)
{
    const rec_key_t *key = &f->st.records.key;
    return key->valid && f->st.active >= 0 && !memcmp(f->st.sessions[f->st.active].hdr, key->hdr, 2);
}

// Whether a write would place curfew entry n (0..3) with its real keystream, not a guess: both
// that the deep key covers it and that flap_command_key_ready's own session check agrees.
bool flap_curfew_entry_verified(const flap_t *f, int n)
{
    return flap_command_key_ready(f) && rec_curfew_entry_verified(&f->st.records.key, &f->deep.key, n);
}

static bool is_blank_number(const uint8_t *number)
{
    static const uint8_t none[FLAP_CHIP_LEN];
    return !memcmp(number, none, FLAP_CHIP_LEN);
}

// The entry of the chip of a pet, NULL if the flap has not shown it.
static const flap_access_t *access_of(const flap_t *f, int slot)
{
    if (slot < 1 || slot > FLAP_MAX_PETS || !(f->cfg.numbered & BIT_(slot - 1))) return NULL;
    for (int i = 0; i < FLAP_MAX_PETS; i++) {
        const flap_access_t *a = &f->st.records.chips[i];
        // the target is the chip number followed by its type
        if (a->access && !memcmp(a->target, f->cfg.numbers[slot - 1], FLAP_CHIP_LEN)) return a;
    }
    return NULL;
}

// the value of a setting for each access of a chip
static const uint8_t ACCESS_VALUES[FLAP_ACCESS_COUNT] = { REC_OUTDOOR, REC_INDOOR, REC_KEEP_OUT, REC_LOCKED };

static int access_of_value(uint8_t value)
{
    for (int access = 0; access < FLAP_ACCESS_COUNT; access++) {
        if (ACCESS_VALUES[access] == value) return access;
    }
    return -1;
}

static const char *ACCESS_NAMES[FLAP_ACCESS_COUNT] = { "Unlocked", "Indoor only", "Keep Out", "Locked" };

const char *flap_access_name(int access)
{
    return access >= 0 && access < FLAP_ACCESS_COUNT ? ACCESS_NAMES[access] : "unknown";
}

int flap_access_from_name(const char *name)
{
    for (int access = 0; access < FLAP_ACCESS_COUNT; access++) {
        if (!strcmp(name, ACCESS_NAMES[access])) return access;
    }
    return -1;
}

int flap_pet_access(const flap_t *f, int slot)
{
    const flap_access_t *a = access_of(f, slot);
    return a ? access_of_value(a->access) : -1;
}

// The flap no longer holds this chip.
static void forget_access(flap_t *f, const uint8_t *target)
{
    for (int i = 0; i < FLAP_MAX_PETS; i++) {
        flap_access_t *a = &f->st.records.chips[i];
        if (!a->access || memcmp(a->target, target, REC_TARGET_LEN)) continue;
        int slot = slot_of_number(f, target);
        memset(a, 0, sizeof *a);
        f->dirty = true;
        if (slot) publish(f, FLAP_PUB_PET, slot);
        return;
    }
}

// Remembers the place and the access of the chip of a setting, or that the flap lost the chip.
static void note_access(flap_t *f, const rec_setting_t *s)
{
    if (!memcmp(s->target, REC_FLAP, REC_TARGET_LEN)) return;
    if (s->value == REC_DELETED) {
        forget_access(f, s->target);
        return;
    }
    if (access_of_value(s->value) < 0) return;
    flap_access_t *entry = NULL;
    for (int i = 0; i < FLAP_MAX_PETS; i++) {    // the entry of the chip, else a free one
        flap_access_t *a = &f->st.records.chips[i];
        if (a->access && !memcmp(a->target, s->target, REC_TARGET_LEN)) {
            entry = a;
            break;
        }
        if (!entry && !a->access) entry = a;
    }
    if (!entry) return;
    memcpy(entry->target, s->target, REC_TARGET_LEN);
    entry->place = s->place;
    entry->access = s->value;
    f->dirty = true;
    int slot = slot_of_number(f, s->target);
    if (slot) publish(f, FLAP_PUB_PET, slot);
}

// The name of the access a setting of that value gives.
static const char *access_name(uint8_t value)
{
    return value == REC_DELETED ? "removed" : flap_access_name(access_of_value(value));
}

const char *flap_setting_access_name(uint8_t value)
{
    return access_name(value);
}

// Reports an access request which failed or cannot be sent.
static void report_pet_failure(flap_t *f, int slot, uint8_t access, const char *reason)
{
    char pet[FLAP_NAME_LEN], target[FLAP_NAME_LEN + 16];
    flap_pet_name(f, slot, pet, sizeof pet);
    snprintf(target, sizeof target, "%s %s", pet, access_name(access));
    snprintf(f->cmd_status, sizeof f->cmd_status, "failed: %s", reason);
    snprintf(f->failure.access, sizeof f->failure.access, "%s", reason);
    f->failure.slot = slot;
    f->failure.access_was = flap_pet_access(f, slot);
    flog(f, "ACCESS COMMAND FAILED (%s): %s", target, reason);
    if (f->ops.command_failed) f->ops.command_failed(f->ops.ctx, target, reason);
    publish(f, FLAP_PUB_LOCK, 0);
    f->refused_pet = slot;
    publish(f, FLAP_PUB_PET, slot);     // shows the access it still has
    f->refused_pet = 0;
}

static void fail_pet(flap_t *f, const char *reason)
{
    int slot = f->pending_pet;
    f->pending_pet = 0;
    report_pet_failure(f, slot, f->pending_access, reason);
}

// ---- reading the memory of a flap using records ----

// Acknowledges the record last received, once the radio is free.
static void list_send_ack(flap_t *f)
{
    if (!f->list.ack_due || !f->utc || !flap_command_key_ready(f)) return;
    uint8_t frame[REC_ACK_LEN];
    rec_build_ack(&f->st.records.key, f->list.ack, f->utc, frame);
    if (f->ops.send_record && f->ops.send_record(f->ops.ctx, frame, sizeof frame, true, true)) f->list.ack_due = false;
}

// Starts a reading. Returns why it cannot, or NULL.
static const char *list_start(flap_t *f, int64_t now_ms)
{
    if (!flap_command_key_ready(f)) return "no command key for the session of the flap";
    if (!f->utc) return "the clock is not synchronised";
    if (f->pending_target >= 0 || f->pending_pet) return "another command is waiting";
    if (f->curfew_write.pending || f->curfew_write.queued) return "the curfew is being written first";
    if (f->curfew_read.pending || f->curfew_read.queued) return "the curfew is being read first";
    if (assign_holds(f)) return "a key is being assigned first";
    rec_key_t *key = &f->st.records.key;
    uint16_t number = (uint16_t)(key->number + 1);
    uint8_t frame[REC_REQUEST_LEN];
    rec_build_list_request(key, number, f->utc, frame);
    if (!f->ops.send_record || !f->ops.send_record(f->ops.ctx, frame, sizeof frame, true, true)) {
        return "another command is waiting";
    }
    key->number = number;
    f->dirty = true;
    f->list.wanted = false;
    f->list.step = 1;
    f->list.taken = false;
    f->list.request = number;
    f->list.ack_due = f->list.any = f->list.last = false;
    f->list.chips = 0;
    f->list.deadline_ms = now_ms + FLAP_LIST_STEP_MS;
    snprintf(f->list.status, sizeof f->list.status, "reading");
    flog(f, "CHIPS: reading the memory of the flap");
    return NULL;
}

// A command of the user takes the radio: the reading starts again afterwards.
static void list_interrupt(flap_t *f, int64_t now_ms)
{
    if (!f->list.step) return;
    f->list.step = 0;
    f->list.ack_due = false;
    f->list.wanted = true;
    f->list.next_ms = now_ms + FLAP_LIST_STEP_MS;
    snprintf(f->list.status, sizeof f->list.status, "interrupted by a command, to be read again");
}

static void list_tick(flap_t *f, flap_time_t t, int64_t now_ms)
{
    if (!f->list.step) {
        if (!f->list.wanted || now_ms < f->list.next_ms) return;
        // silently tried again while it cannot start, e.g. in listening mode
        if (list_start(f, now_ms)) f->list.next_ms = now_ms + FLAP_LIST_STEP_MS;
        return;
    }
    list_send_ack(f);
    bool done = f->list.last && !f->list.ack_due;
    if (!done && now_ms < f->list.deadline_ms) return;
    if (f->list.any) {              // the last place, or the flap has nothing more to say
        unsigned chips = 0;
        for (uint32_t bits = f->list.chips; bits; bits &= bits - 1) chips++;
        char at[16] = "";
        if (t.valid) snprintf(at, sizeof at, " at %02u:%02u", t.hour % 100u, t.min % 100u);
        snprintf(f->list.status, sizeof f->list.status, "%u chips read%s", chips, at);
        f->list.tries = 0;
    } else {
        snprintf(f->list.status, sizeof f->list.status, "failed: no answer from the flap");
        f->refuses = !f->list.taken;
        if (++f->list.tries < FLAP_LIST_TRIES) {
            f->list.wanted = true;
            f->list.next_ms = now_ms + FLAP_LIST_RETRY_MS;
        }
    }
    f->list.step = 0;
    f->list.ack_due = false;
    flog(f, "CHIPS: %s", f->list.status);
}

// Adds a chip of the flap that no pet has, under the default name of a free slot.
static void add_chip_pet(flap_t *f, const uint8_t number[FLAP_CHIP_LEN], unsigned place)
{
    // a number which cannot be written in the configuration would not survive a restart
    char text[FLAP_CHIP_TEXT];
    uint8_t back[FLAP_CHIP_LEN];
    flap_format_chip(number, text);
    if (!parse_chip(text, strlen(text), back) || memcmp(back, number, FLAP_CHIP_LEN)) {
        flog(f, "CHIPS: place %u holds a number which cannot be stored", place);
        return;
    }
    for (int slot = 1; slot <= FLAP_MAX_PETS; slot++) {
        if (flap_pet_known(f, slot)) continue;
        set_number(f, slot, number);
        flog(f, "CHIPS: new chip at place %u added as Pet %d", place, slot);
        return;
    }
    flog(f, "CHIPS: no free pet for the chip at place %u", place);
}

// What a place of the memory holds: a chip and its access, or nothing.
static void list_place(flap_t *f, const rec_setting_t *s)
{
    if (!s->place || s->place > REC_PLACES) return;
    // whatever the place held before has left it
    for (int i = 0; i < FLAP_MAX_PETS; i++) {
        flap_access_t *a = &f->st.records.chips[i];
        if (!a->access || a->place != s->place || !memcmp(a->target, s->target, REC_TARGET_LEN)) continue;
        int slot = slot_of_number(f, a->target);
        memset(a, 0, sizeof *a);
        f->dirty = true;
        if (slot) publish(f, FLAP_PUB_PET, slot);
    }
    if (!memcmp(s->target, REC_FLAP, REC_TARGET_LEN)) return;      // an empty place
    uint8_t type = s->target[REC_TARGET_LEN - 1];
    if ((type != 1 && type != 3) || access_of_value(s->value) < 0 || is_blank_number(s->target)) {
        flog(f, "CHIPS: place %u is not understood", s->place);
        return;
    }
    f->list.chips |= BIT_(s->place - 1);
    if (!slot_of_number(f, s->target)) add_chip_pet(f, s->target, s->place);
    note_access(f, s);
    int slot = slot_of_number(f, s->target);
    if (!slot) return;
    char pet[FLAP_NAME_LEN];
    flap_pet_name(f, slot, pet, sizeof pet);
    flog(f, "CHIPS: place %u: %s, %s", s->place, pet, access_name(s->value));
}

// Whether a report of this length holds one record of the memory: alone, or followed by
// those of passages made meanwhile. The reports of a change of setting have other lengths.
static bool is_list_length(size_t n)
{
    return n >= REC_LIST_LEN && (n - REC_LIST_LEN) % LONG_RECORD == 0;
}

// Keeps the time the flap wrote in a report, with the time the hub heard it.
static void note_record_clock(flap_t *f, const rec_setting_t *s, flap_time_t t)
{
    if (!s->time || !t.valid) return;
    f->record_clock.flap_utc = s->time;
    f->record_clock.heard_utc = t.utc;
}

// True if the report belongs to the reading.
static bool list_report(flap_t *f, const uint8_t *b, size_t n, int64_t now_ms, flap_time_t t)
{
    if (!f->list.step) return false;
    const rec_key_t *key = &f->st.records.key;
    rec_setting_t s;
    uint16_t record;
    if (rec_read_answer(key, b, n, f->list.request, &record)) {
        f->list.step = 2;       // place 0, the flap itself, only needs to be acknowledged
    } else if (f->list.step == 2 && is_list_length(n) && rec_read_report(key, b, n, &s) && !s.end) {
        record = s.number;
        note_record_clock(f, &s, t);
        list_place(f, &s);
        f->list.any = true;
        if (s.place >= REC_PLACES) f->list.last = true;
    } else {
        return false;
    }
    f->list.ack = record;
    f->list.ack_due = true;
    f->list.deadline_ms = now_ms + FLAP_LIST_STEP_MS;
    list_send_ack(f);
    return true;
}

void flap_connected(flap_t *f, int64_t now_ms)
{
    if (!f->st.records.key.valid || f->list.step) return;    // another kind of flap
    f->list.wanted = true;
    f->list.tries = 0;
    f->list.next_ms = now_ms + FLAP_LIST_WAIT_MS;
}

void flap_refuse_chips(flap_t *f, const char *reason)
{
    snprintf(f->list.status, sizeof f->list.status, "failed: %s", reason);
    flog(f, "CHIPS: %s", f->list.status);
}

void flap_read_chips(flap_t *f, int64_t now_ms)
{
    if (f->list.step) return;       // already reading
    f->list.tries = 0;
    const char *why = list_start(f, now_ms);
    if (why) flap_refuse_chips(f, why);
}

// Sends a setting with the key of the session. Returns why it cannot, or NULL.
static const char *send_setting(flap_t *f, rec_setting_t *s, int64_t now_ms)
{
    if (!flap_command_key_ready(f)) return NO_KEY;
    if (!f->utc) return "the clock is not synchronised";
    if (f->pending_target >= 0 || f->pending_pet || f->time_set.pending || f->curfew_write.pending ||
        assign_holds(f)) {
        return BUSY;
    }
    rec_key_t *key = &f->st.records.key;
    s->number = (uint16_t)(key->number + 1);
    uint8_t frame[REC_SETTING_LEN];
    rec_build(key, s, f->utc, frame);
    if (!f->ops.send_record || !f->ops.send_record(f->ops.ctx, frame, sizeof frame, false, false)) return BUSY;
    memset(&f->sent, 0, sizeof f->sent);
    list_interrupt(f, now_ms);
    key->number = s->number;
    f->dirty = true;
    return NULL;
}

void flap_refuse_time(flap_t *f, const char *reason)
{
    snprintf(f->time_set.status, sizeof f->time_set.status, "failed: %s", reason);
    flog(f, "TIME: %s", f->time_set.status);
}

void flap_refuse_curfew_write(flap_t *f, const char *reason)
{
    snprintf(f->curfew_write.status, sizeof f->curfew_write.status, "failed: %s", reason);
    flog(f, "CURFEW WRITE: %s", f->curfew_write.status);
}

#define STATE_ANSWER_MS 60000   // how long the answers to a state request are waited for

bool flap_request_state(flap_t *f, uint8_t type, int64_t now_ms)
{
    rec_key_t *key = &f->st.records.key;
    const char *why = NULL;
    if (!flap_command_key_ready(f)) why = NO_KEY;
    else if (!f->utc) why = "the clock is not synchronised";
    else if (f->pending_target >= 0 || f->pending_pet || f->time_set.pending || f->list.step || f->probe.pending ||
             f->curfew_write.pending || assign_holds(f))
        why = "another command is waiting";
    if (why) {
        flog(f, "STATE: not sent, %s", why);
        return false;
    }
    uint16_t number = (uint16_t)(key->number + 1);
    uint8_t frame[REC_REQUEST_LEN];
    rec_build_state_request(key, number, f->utc, type, frame);
    if (!f->ops.send_record || !f->ops.send_record(f->ops.ctx, frame, sizeof frame, true, true)) {
        flog(f, "STATE: not sent, another command is waiting");
        return false;
    }
    key->number = number;
    f->dirty = true;
    f->probe.pending = true;
    f->probe.type = type;
    f->probe.number = number;
    f->probe.acked = 0;
    f->probe.asked_ms = now_ms;
    f->probe.deadline_ms = now_ms + STATE_ANSWER_MS;
    flog(f, "STATE: request %02x number %u sent", type, number);
    return true;
}

// Whether a command to the flap is in flight right now: a reason to retry shortly rather than
// fail for good, unlike flap_command_key_ready or the clock being unset, which do not clear on
// their own -- see flap_read_curfew, flap_resolve_curfew_key and flap_write_curfew_memory's own
// queue, each retried by flap_tick once this turns false.
static bool flap_command_in_flight(const flap_t *f)
{
    return f->pending_target >= 0 || f->pending_pet || f->time_set.pending || f->probe.pending ||
           f->curfew_write.pending || assign_holds(f);
}

// The same for what also waits for a chip read, which runs for minutes after every reconnect.
// Reading and writing the curfew do not: they interrupt the chips.
static bool flap_busy_briefly(const flap_t *f)
{
    return flap_command_in_flight(f) || f->list.step;
}

static void read_curfew(flap_t *f, int64_t now_ms)
{
    f->curfew_read.queued = false;
    // a flap using records answers only in its own brief radio windows, so one attempt seldom
    // lands: keep asking across its check-ins until this window is up (flap_tick re-queues each
    // time an attempt goes unanswered). The window is set once, when the reading first starts.
    if (f->curfew_read.deadline_ms <= now_ms) f->curfew_read.deadline_ms = now_ms + FLAP_CURFEW_READ_MS;
    if (flap_command_in_flight(f)) {
        f->curfew_read.queued = true;
        snprintf(f->curfew_read.status, sizeof f->curfew_read.status,
                 "queued: another command is in the way, retrying once it is done");
        return;
    }
    // somebody waits for the curfew, nobody for the chips: they are read again afterwards, and
    // what the flap still sends of them is acknowledged by probe_report
    list_interrupt(f, now_ms);
    if (!flap_request_state(f, REC_CURFEW, now_ms)) {
        snprintf(f->curfew_read.status, sizeof f->curfew_read.status, "failed: another command is waiting");
        return;
    }
    f->probe.deadline_ms = now_ms + FLAP_CURFEW_ANSWER_MS;
    f->curfew_read.pending = true;
    snprintf(f->curfew_read.status, sizeof f->curfew_read.status, "reading the flap's memory...");
}

// The outcome of a curfew write no longer matters: forgets it, unless the write is still going on.
static void forget_curfew_write(flap_t *f)
{
    if (f->curfew_write.pending || f->curfew_write.queued || f->curfew_write.verify || f->curfew_chain.active) return;
    f->curfew_write.status[0] = '\0';
}

void flap_read_curfew(flap_t *f, int64_t now_ms)
{
    forget_curfew_write(f);
    read_curfew(f, now_ms);
}

// The plain bytes of a report of the session as far as the key goes, then the rest as received:
// what to log of a frame which is not understood. False if it is not a report of the session.
static bool describe_report(const flap_t *f, const uint8_t *b, size_t n, uint8_t p[REC_KEY_LEN], char *text,
                            size_t size)
{
    return rec_describe_report(&f->st.records.key, b, n, p, text, size);
}

static bool same_window(const rec_curfew_entry_t *a, const rec_curfew_entry_t *b);

// Off, from 12:00 to 12:05.
static bool is_curfew_placeholder(const rec_curfew_entry_t *e)
{
    return !e->on && e->start_hour == 12 && e->start_min == 0 && e->end_hour == 12 && e->end_min == 5;
}

// Shows a curfew just read from the flap in the hub's own curfew fields (cfg), so the fields
// always match what is really in the flap -- whether it was just written there or read back.
// The flap keeps the times in UTC; the fields are local, so each window is shifted by the hub's
// current UTC offset (DST included). Only a reading that decoded every entry (reach >= 9) is
// taken, so a guessed time is never shown. The ON windows fill the fields in order (window 1 =
// the first, the rest the extra windows); OFF windows (the flap's 12:00-12:05 placeholders) are
// left out. All four are kept in their places too, with their switch, for the page (cfg.held).
// Nothing is written back to the flap.
static void adopt_curfew_from_reading(flap_t *f)
{
    for (int i = 0; i < 4; i++) if (f->curfew_read.reach[i] < 9) return;
    int off = f->ops.utc_offset_min ? f->ops.utc_offset_min(f->ops.ctx) : 0;
    uint16_t lo[4], hi[4];
    int count = 0;
    for (int i = 0; i < 4; i++) {
        rec_curfew_entry_t e = f->curfew_read.entries[i];
        // a window never used: 12:00 in UTC, or in local time when this hub wrote it
        bool placeholder = is_curfew_placeholder(&e);
        rec_curfew_shift(&e, off);      // UTC on the air -> local in the fields
        placeholder = placeholder || is_curfew_placeholder(&e);
        memset(&f->cfg.held[i], 0, sizeof f->cfg.held[i]);
        if (!placeholder) {
            f->cfg.held[i].lock_min = (uint16_t)(e.start_hour * 60 + e.start_min);
            f->cfg.held[i].unlock_min = (uint16_t)(e.end_hour * 60 + e.end_min);
            f->cfg.held[i].used = true;
            f->cfg.held[i].on = e.on;
        }
        if (!e.on) continue;
        lo[count] = (uint16_t)(e.start_hour * 60 + e.start_min);
        hi[count] = (uint16_t)(e.end_hour * 60 + e.end_min);
        count++;
    }
    f->cfg.fallback_lock_min = count ? lo[0] : 0;
    f->cfg.fallback_unlock_min = count ? hi[0] : 0;
    for (int i = 0; i < FLAP_CURFEW_EXTRA; i++) {
        bool used = i + 1 < count;
        f->cfg.extra[i].on = used;
        f->cfg.extra[i].lock_min = used ? lo[i + 1] : 0;
        f->cfg.extra[i].unlock_min = used ? hi[i + 1] : 0;
    }
    f->cfg.held_known = true;
    f->cfg_dirty = true;    // the times live in cfg: persist them, or they are lost on reboot
    flog(f, "CURFEW: %d window%s from the flap shown in the hub's fields", count, count == 1 ? "" : "s");
}

// Reads a curfew record out of a report -- whether it answers a state request or the flap sent it
// on its own -- decoded as far as the command key reaches, or further with a deep key already
// solved for this same session. Takes the reading in and stops any retry. Does nothing (the last
// reading stays) and returns false if no curfew record turns up within what the key reaches.
static bool apply_curfew_reading(flap_t *f, const uint8_t *b, size_t n)
{
    const rec_key_t *key = &f->st.records.key;
    bool deep_matches = f->deep.key.valid && f->deep.key.hdr[0] == key->hdr[0] && f->deep.key.hdr[1] == key->hdr[1];
    const uint8_t *k = key->k;
    size_t reach = REC_KEY_LEN;
    if (deep_matches) {
        k = f->deep.key.k;
        reach = f->deep.key.reach;
        size_t entries_reach = (size_t)f->deep.key.entries_at + f->deep.key.entries_known;
        if (f->deep.key.entries_known && entries_reach > reach) reach = entries_reach;
    }
    if (!rec_read_curfew(k, reach, b, n, f->curfew_read.entries, f->curfew_read.reach)) return false;
    f->curfew_read.got = true;
    f->curfew_read.pending = false;
    f->curfew_read.queued = false;
    f->curfew_read.deadline_ms = 0;     // answered: stop the retrying across the flap's check-ins
    f->curfew_read.status[0] = '\0';
    f->dirty = true;
    char line[200] = "";
    size_t at = 0;
    for (int i = 0; i < 4 && at + 4 < sizeof line; i++) {
        uint8_t r = f->curfew_read.reach[i];
        const rec_curfew_entry_t *e = &f->curfew_read.entries[i];
        at += (size_t)snprintf(line + at, sizeof line - at, "%s%d: ", i ? ", " : "", i);
        if (r >= 6) {
            at += (size_t)snprintf(line + at, sizeof line - at, "%u:%02u-%u:%02u (hour mod 8) %s",
                                   e->start_hour, e->start_min, e->end_hour, e->end_min, e->on ? "on" : "off");
        } else if (r >= 2) {
            at += (size_t)snprintf(line + at, sizeof line - at, "%u:%02u (hour mod 8), end not reached",
                                   e->start_hour, e->start_min);
        } else {
            at += (size_t)snprintf(line + at, sizeof line - at, "not reached");
        }
    }
    flog(f, "CURFEW MEMORY: %s", line);
    if (f->curfew_write.verify) {
        f->curfew_write.verify = false;
        bool known = true, same = true;
        for (int i = 0; i < 4; i++) {
            if (f->curfew_read.reach[i] < 9) known = false;
            else if (!same_window(&f->curfew_read.entries[i], &f->curfew_write.entries[i])) same = false;
        }
        snprintf(f->curfew_write.status, sizeof f->curfew_write.status, "%s",
                 !known ? "acknowledged; the reading is too short to confirm it"
                 : same ? "confirmed in the flap's memory" : "acknowledged, but the flap's memory differs");
        flog(f, "CURFEW WRITE: %s", f->curfew_write.status);
    }
    adopt_curfew_from_reading(f);
    return true;
}

// The curfew record of a report answering a state request of type REC_CURFEW, decoded as far
// as the command key reaches, or further with a deep key already solved (rec_solve_further)
// for this same session -- usually nothing of it either way, both falling short of byte 35.
static bool probe_curfew(flap_t *f, const uint8_t *b, size_t n)
{
    const rec_key_t *key = &f->st.records.key;
    bool deep_matches = f->deep.key.valid && f->deep.key.hdr[0] == key->hdr[0] && f->deep.key.hdr[1] == key->hdr[1];
    if (f->curfew_resolve.pending) {
        f->curfew_resolve.pending = false;
        // jumps straight to the entries over whatever lies before them, unread -- no capture
        // needed; only a command long enough to reach them (rec_extend_curfew_key) grows
        // reach itself, which this never touches
        int added = rec_jump_curfew_key(&f->deep.key, key, b, n, f->curfew_resolve.entries, f->utc);
        if (added == 0 && deep_matches && !f->deep.key.entries_known) added = rec_extend_curfew_key(&f->deep.key, b, n, f->curfew_resolve.entries);
        rec_curfew_entry_t found_entries[4];
        uint8_t found_reach[4];
        bool found = rec_read_curfew(key->k, REC_KEY_LEN, b, n, found_entries, found_reach);
        if (added > 0) {
            snprintf(f->curfew_resolve.status, sizeof f->curfew_resolve.status,
                     "solved %d more byte%s of the entries", added, added == 1 ? "" : "s");
        } else if (added < 0) {
            snprintf(f->curfew_resolve.status, sizeof f->curfew_resolve.status,
                     "failed: disagreed with what the flap already confirmed -- wrong table?");
        } else if (found) {
            snprintf(f->curfew_resolve.status, sizeof f->curfew_resolve.status,
                     "failed: nothing more to solve from this reading");
        } else {
            snprintf(f->curfew_resolve.status, sizeof f->curfew_resolve.status,
                     "failed: no curfew record found in this reading");
        }
        flog(f, "CURFEW KEY: %s", f->curfew_resolve.status);
        f->dirty = true;
    }
    return apply_curfew_reading(f, b, n);
}

// Logs a report heard while a state was asked for, and acknowledges its record.
static void probe_report(flap_t *f, const uint8_t *b, size_t n, int64_t now_ms)
{
    uint8_t p[REC_KEY_LEN] = { 0 };
    char text[160];
    if (!describe_report(f, b, n, p, text, sizeof text)) return;
    flog(f, "STATE: %s", text);
    // the curfew is a single record: once it is there, nothing more is waited for
    if (f->probe.type == REC_CURFEW && probe_curfew(f, b, n)) f->probe.pending = false;
    else if (f->curfew_read.pending) {
        // it still has other records to send first: the answer follows them, unless the request was lost
        int64_t silent = now_ms + FLAP_CURFEW_ANSWER_MS, last = f->probe.asked_ms + STATE_ANSWER_MS;
        f->probe.deadline_ms = silent < last ? silent : last;
    }
    uint16_t record = (uint16_t)(p[10] << 8 | p[9]);
    if (p[7] == 0 || record == f->probe.acked || !f->utc) return;     // an acknowledgement needs none
    uint8_t frame[REC_ACK_LEN];
    rec_build_ack_of(&f->st.records.key, record, f->utc, p[7], frame);
    if (f->ops.send_record && f->ops.send_record(f->ops.ctx, frame, sizeof frame, true, true)) f->probe.acked = record;
}

void flap_set_time(flap_t *f, int64_t now_ms, int offset_min)
{
    const char *why = NULL;
    rec_key_t *key = &f->st.records.key;
    uint8_t frame[REC_TIME_LEN];
    if (!flap_command_key_ready(f)) why = NO_KEY;
    else if (!f->utc) why = "the clock is not synchronised";
    else if (f->pending_target >= 0 || f->pending_pet || f->time_set.pending || f->curfew_write.pending ||
             assign_holds(f)) {
        why = "another command is waiting";
    }
    if (!why) {
        rec_build_time(key, (uint16_t)(key->number + 1), f->utc + offset_min * 60, frame);
        if (!f->ops.send_record || !f->ops.send_record(f->ops.ctx, frame, sizeof frame, false, false)) {
            why = "another command is waiting";
        }
    }
    if (why) {
        flap_refuse_time(f, why);
        return;
    }
    memset(&f->sent, 0, sizeof f->sent);
    list_interrupt(f, now_ms);
    key->number++;
    f->dirty = true;
    f->time_set.pending = true;
    f->time_set.number = key->number;
    f->time_set.deadline_ms = now_ms + FLAP_REC_TIMEOUT_MS;
    snprintf(f->time_set.status, sizeof f->time_set.status, "sent, waiting for the flap");
    flog(f, "TIME: command %u sent%s", (unsigned)key->number, offset_min ? " with an offset" : "");
}

// The acknowledgement of the time command in flight. True if the report is that.
static bool hear_time_ack(flap_t *f, const uint8_t *b, size_t n)
{
    if (!f->time_set.pending || !rec_read_ack_of(&f->st.records.key, b, n, f->time_set.number, REC_TIME)) {
        return false;
    }
    f->time_set.pending = false;
    unsigned day = (unsigned)(f->utc % 86400);
    snprintf(f->time_set.status, sizeof f->time_set.status, "acknowledged at %02u:%02u:%02u UTC", day / 3600,
             day / 60 % 60, day % 60);
    flog(f, "TIME: the flap acknowledged the command");
    return true;
}

// The acknowledgement of the curfew write in flight (type 0x00, data 12 00 00, same short
// ack as any other command of the session). True if the report is that.
static bool hear_curfew_write_ack(flap_t *f, const uint8_t *b, size_t n)
{
    if (!f->curfew_write.pending || !rec_read_ack_of(&f->st.records.key, b, n, f->curfew_write.number, REC_CURFEW)) {
        return false;
    }
    f->curfew_write.pending = false;
    snprintf(f->curfew_write.status, sizeof f->curfew_write.status, "acknowledged by the flap");
    flog(f, "CURFEW WRITE: acknowledged");
    f->curfew_write.verify = true;
    f->curfew_read.queued = true;      // read it back as soon as nothing is in the way
    return true;
}

void flap_resolve_curfew_key(flap_t *f, const rec_curfew_entry_t entries[4], int64_t now_ms)
{
    memcpy(f->curfew_resolve.entries, entries, sizeof f->curfew_resolve.entries);
    f->curfew_resolve.known = true;
    f->curfew_resolve.queued = false;
    if (!flap_command_key_ready(f)) {
        snprintf(f->curfew_resolve.status, sizeof f->curfew_resolve.status, "failed: %s", NO_KEY);
        return;
    }
    if (!f->utc) {
        snprintf(f->curfew_resolve.status, sizeof f->curfew_resolve.status, "failed: the clock is not synchronised");
        return;
    }
    if (flap_busy_briefly(f)) {
        f->curfew_resolve.queued = true;
        snprintf(f->curfew_resolve.status, sizeof f->curfew_resolve.status,
                 "queued: another command is in the way, retrying once it is done");
        flog(f, "CURFEW KEY: %s", f->curfew_resolve.status);
        return;
    }
    if (!flap_request_state(f, REC_CURFEW, now_ms)) {
        snprintf(f->curfew_resolve.status, sizeof f->curfew_resolve.status, "failed: another command is waiting");
        return;
    }
    f->curfew_resolve.pending = true;
    snprintf(f->curfew_resolve.status, sizeof f->curfew_resolve.status, "reading the flap's memory...");
}

// Minutes since midnight of a window's start or end, 0..1439: the real hour as typed in for a
// write, not the "mod 8" a reading back only ever gives (rec_curfew_entry_t's own comment).
static int curfew_minutes(uint8_t hour, uint8_t min)
{
    return hour * 60 + min;
}

// Whether two on windows overlap or coincide, wrapping at midnight (23:00-05:00 is one range
// split in two: 23:00-24:00 and 00:00-05:00). Off windows, or a window against itself, are
// never checked: see flap_write_curfew_memory.
static bool curfew_windows_overlap(const rec_curfew_entry_t *a, const rec_curfew_entry_t *b)
{
    int as = curfew_minutes(a->start_hour, a->start_min), ae = curfew_minutes(a->end_hour, a->end_min);
    int bs = curfew_minutes(b->start_hour, b->start_min), be = curfew_minutes(b->end_hour, b->end_min);
    int ar[2][2] = { { as, ae > as ? ae : 1440 }, { 0, ae > as ? -1 : ae } };
    int br[2][2] = { { bs, be > bs ? be : 1440 }, { 0, be > bs ? -1 : be } };
    for (int i = 0; i < 2; i++) {
        if (ar[i][1] < 0) continue;
        for (int j = 0; j < 2; j++) {
            if (br[j][1] < 0) continue;
            if (ar[i][0] < br[j][1] && br[j][0] < ar[i][1]) return true;
        }
    }
    return false;
}

// The official hub (and, it seems, the flap itself) never has two on windows overlap, or even
// coincide exactly: NULL if entries respects that, else why not.
static const char *curfew_entries_why_invalid(const rec_curfew_entry_t entries[4])
{
    for (int i = 0; i < 4; i++) {
        if (!entries[i].on) continue;
        if (curfew_minutes(entries[i].start_hour, entries[i].start_min) ==
            curfew_minutes(entries[i].end_hour, entries[i].end_min)) {
            return "a window cannot start and end at the same time";
        }
        for (int j = i + 1; j < 4; j++) {
            if (entries[j].on && curfew_windows_overlap(&entries[i], &entries[j])) {
                return "two windows overlap or coincide";
            }
        }
    }
    return NULL;
}

void flap_write_curfew_memory(flap_t *f, const rec_curfew_entry_t entries[4], int64_t now_ms)
{
    rec_key_t *key = &f->st.records.key;
    memcpy(f->curfew_write.entries, entries, sizeof f->curfew_write.entries);
    f->curfew_write.queued = false;
    const char *why = curfew_entries_why_invalid(entries);
    if (!why) {
        if (!flap_command_key_ready(f)) why = NO_KEY;
        else if (!f->utc) why = "the clock is not synchronised";
    }
    if (why) {
        snprintf(f->curfew_write.status, sizeof f->curfew_write.status, "failed: %s", why);
        flog(f, "CURFEW WRITE: %s", f->curfew_write.status);
        return;
    }
    if (flap_command_in_flight(f)) {
        f->curfew_write.queued = true;
        snprintf(f->curfew_write.status, sizeof f->curfew_write.status,
                 "queued: another command is in the way, retrying once it is done");
        flog(f, "CURFEW WRITE: %s", f->curfew_write.status);
        return;
    }
    uint16_t number = (uint16_t)(key->number + 1);
    uint8_t frame[REC_CURFEW_LEN];
    rec_build_curfew(key, &f->deep.key, number, f->utc, entries, frame);
    // true (readonly): rides the flap's own check-in while listening too, same as a state
    // request -- the official hub never learns the number this uses, so one of its own
    // commands could later be rejected as already seen; accepted for now to validate the write
    if (!f->ops.send_record || !f->ops.send_record(f->ops.ctx, frame, sizeof frame, false, true)) {
        snprintf(f->curfew_write.status, sizeof f->curfew_write.status, "failed: another command is waiting");
        return;
    }
    list_interrupt(f, now_ms);
    key->number = number;
    f->dirty = true;
    f->curfew_write.pending = true;
    f->curfew_write.number = number;
    f->curfew_write.deadline_ms = now_ms + FLAP_REC_TIMEOUT_MS;
    snprintf(f->curfew_write.status, sizeof f->curfew_write.status, "sent, waiting for the flap");
    flog(f, "CURFEW WRITE: command %u sent", (unsigned)number);
    // plain bytes 8..57 (a zero keystream gives the plaintext back), to compare with the official write
    rec_key_t clear = *key;
    memset(clear.k, 0, sizeof clear.k);
    uint8_t plain[REC_CURFEW_LEN];
    rec_build_curfew(&clear, NULL, number, f->utc, entries, plain);
    char hex[2 * REC_CURFEW_LEN + 1];
    rec_to_hex(plain + 8, REC_CURFEW_LEN - 9, hex);
    flog(f, "CURFEW WRITE: plain bytes 8..57: %s", hex);
}

#define CHAIN_TIMEOUT_MS  (10 * 60 * 1000)
#define CHAIN_RETRY_MS    8000

static bool same_window(const rec_curfew_entry_t *a, const rec_curfew_entry_t *b)
{
    return a->start_hour == b->start_hour && a->start_min == b->start_min && a->end_hour == b->end_hour &&
           a->end_min == b->end_min && a->on == b->on;
}

static void chain_end(flap_t *f, const char *status)
{
    f->curfew_chain.active = false;
    snprintf(f->curfew_write.status, sizeof f->curfew_write.status, "%s", status);
    flog(f, "CURFEW WRITE: %s", f->curfew_write.status);
}

void flap_write_curfew_chained(flap_t *f, const rec_curfew_entry_t wanted[4], int64_t now_ms)
{
    const char *why = curfew_entries_why_invalid(wanted);
    if (!why && !f->curfew_resolve.known) why = "give the windows the flap holds first (resolve)";
    if (why) {
        snprintf(f->curfew_write.status, sizeof f->curfew_write.status, "failed: %s", why);
        flog(f, "CURFEW WRITE: %s", f->curfew_write.status);
        return;
    }
    memcpy(f->curfew_chain.wanted, wanted, sizeof f->curfew_chain.wanted);
    f->curfew_chain.active = true;
    f->curfew_chain.deadline_ms = now_ms + CHAIN_TIMEOUT_MS;
    f->curfew_chain.last_try_ms = 0;
    snprintf(f->curfew_write.status, sizeof f->curfew_write.status, "waiting for a session whose key covers all windows");
    flog(f, "CURFEW WRITE: %s", f->curfew_write.status);
}

static void chain_tick(flap_t *f, int64_t now_ms)
{
    if (now_ms >= f->curfew_chain.deadline_ms) {
        chain_end(f, "failed: no session gave a key covering all windows in ten minutes");
        return;
    }
    if (!flap_command_key_ready(f) || f->curfew_resolve.pending || f->curfew_resolve.queued ||
        f->curfew_write.pending || f->curfew_write.queued) {
        return;
    }
    const rec_key_t *key = &f->st.records.key;
    bool covered = true;
    for (int i = 0; i < 4; i++) covered = covered && rec_curfew_entry_verified(key, &f->deep.key, i);
    if (covered) {
        // the reading just decoded with that key must be what the windows given said it was:
        // otherwise they were not the flap's, and the key solved from them is wrong
        bool agree = f->curfew_read.got;
        for (int i = 0; i < 4 && agree; i++) {
            agree = f->curfew_read.reach[i] >= 9 && same_window(&f->curfew_read.entries[i], &f->curfew_resolve.entries[i]);
        }
        if (!agree) {
            chain_end(f, "failed: the flap's curfew is not the one given, nothing written");
            return;
        }
        f->curfew_chain.active = false;
        // the reading just answered: its probe stays open a minute for further answers, longer
        // than a session lasts, so it must not keep the write waiting; the list of settings
        // being read gives way as it does for any command
        f->probe.pending = false;
        list_interrupt(f, now_ms);
        flap_write_curfew_memory(f, f->curfew_chain.wanted, now_ms);
        return;
    }
    if (now_ms - f->curfew_chain.last_try_ms >= CHAIN_RETRY_MS) {
        f->curfew_chain.last_try_ms = now_ms;
        flap_resolve_curfew_key(f, f->curfew_resolve.entries, now_ms);
    }
}

// Sends a lock mode to a flap using records. Returns why it cannot, or NULL.
static const char *send_lock_setting(flap_t *f, int mode, int64_t now_ms)
{
    rec_setting_t s = { .value = lock_value(mode), .end = REC_FLAP_END };
    memcpy(s.target, REC_FLAP, REC_TARGET_LEN);
    const char *why = send_setting(f, &s, now_ms);
    if (why) return why;
    f->pending_target = mode;
    f->pending_deadline_ms = now_ms + FLAP_REC_TIMEOUT_MS;
    snprintf(f->cmd_status, sizeof f->cmd_status, "sending %s", flap_lock_name(mode));
    publish(f, FLAP_PUB_LOCK, 0);
    return NULL;
}

bool flap_curfew_enabled(const flap_t *f)
{
    return f->st.records.key.valid ? f->st.hub_curfew != 0 : f->st.lock_mode == FLAP_LOCK_CURFEW;
}

bool flap_curfew_offered(const flap_t *f, bool wanted)
{
    // a flap using records keeps its curfew in its own memory: offered once the assigned deep key
    // reaches its windows, so the button writing them there is shown. The hub no longer applies a
    // curfew by radio, so neither the checkbox nor a stored flag offers it.
    if (f->st.records.key.valid) return flap_curfew_entry_verified(f, 0);
    if (wanted || flap_curfew_enabled(f)) return true;
    bool registers = f->st.curfew.valid;
    for (int i = 0; i < FLAP_MAX_SESSIONS; i++) registers |= f->st.sessions[i].verified;
    return registers;
}

int flap_reported_lock(const flap_t *f)
{
    return f->st.records.key.valid && f->st.hub_curfew ? FLAP_LOCK_CURFEW : f->st.lock_mode;
}

static void set_hub_curfew(flap_t *f, bool on)
{
    if (f->st.hub_curfew == on) return;
    f->st.hub_curfew = on;
    f->curfew_sent = f->curfew_applied = -1;
    f->curfew_retry_ms = 0;
    f->dirty = true;
    flog(f, "CURFEW %s", on ? "on: applied by the hub" : "off");
    publish(f, FLAP_PUB_ALL, 0);
}

void flap_request_curfew(flap_t *f, bool on, int64_t now_ms)
{
    if (!f->st.records.key.valid) {     // the flap keeps its own curfew in registers
        flap_request_lock(f, on ? FLAP_LOCK_CURFEW : FLAP_LOCK_UNLOCKED, now_ms);
        return;
    }
    // a flap using records keeps its curfew in its own memory (flap_write_curfew_memory), where it
    // holds even when the hub is down. The hub no longer applies a curfew by radio, so there is
    // nothing to switch on; turning it off just unlocks the flap.
    set_hub_curfew(f, false);
    if (on) reject_cmd(f, CURFEW_ONBOARD, FLAP_LOCK_CURFEW);
    else flap_request_lock(f, FLAP_LOCK_UNLOCKED, now_ms);
}

// Keeps the flap in during the curfew times and unlocks it otherwise. Only the changes are
// sent, and again until the flap confirms them.
static void curfew_tick(flap_t *f, flap_time_t t, int64_t now_ms)
{
    if (!f->st.hub_curfew || !f->st.records.key.valid || !t.valid) return;
    uint16_t lo, hi, now = (uint16_t)(t.hour * 60 + t.min);
    flap_curfew_window(f, &lo, &hi);
    bool inside = in_window(lo, hi, now) || in_extra_windows(f, now);
    int want = inside ? FLAP_LOCK_KEEP_IN : FLAP_LOCK_UNLOCKED;
    if (want == f->curfew_applied || f->pending_target >= 0 || f->pending_pet) return;
    if (want == f->curfew_sent && f->st.lock_mode == want) {
        f->curfew_applied = want;
        return;
    }
    if (now_ms < f->curfew_retry_ms) return;
    f->curfew_retry_ms = now_ms + FLAP_CURFEW_RETRY_MS;
    const char *why = send_lock_setting(f, want, now_ms);
    if (why) {
        flog(f, "CURFEW: cannot set %s: %s", flap_lock_name(want), why);
    } else {
        f->curfew_sent = want;
        flog(f, "CURFEW: %s", flap_lock_name(want));
    }
}

// A setting reported by the flap: what it is now set to.
static void handle_setting_report(flap_t *f, const rec_setting_t *s)
{
    if (!memcmp(s->target, REC_FLAP, REC_TARGET_LEN)) {
        if (s->place) return;       // an empty place of its memory, not its lock
        int mode = lock_of_value(s->value);
        if (mode < 0) {
            flog(f, "LOCK MODE: value %02x is not known", s->value);
            return;
        }
        f->st.lock_mode = (int8_t)mode;
        f->dirty = true;
        flog(f, "LOCK MODE -> %s", flap_lock_name(mode));
        if (f->pending_target >= 0 && mode != f->pending_target) {
            char reason[80];
            snprintf(reason, sizeof reason, "flap reported %s instead of %s", flap_lock_name(mode),
                     flap_lock_name(f->pending_target));
            fail_cmd(f, reason, -1);
            return;
        }
        f->pending_target = -1;
        snprintf(f->cmd_status, sizeof f->cmd_status, "confirmed");
        publish(f, FLAP_PUB_LOCK, 0);
        return;
    }
    int slot = slot_of_number(f, s->target);
    const flap_access_t *known = slot ? access_of(f, slot) : NULL;
    bool unchanged = known && known->access == s->value;
    note_access(f, s);
    if (!slot) return;
    char pet[FLAP_NAME_LEN];
    flap_pet_name(f, slot, pet, sizeof pet);
    flog(f, "ACCESS: %s -> %s", pet, access_name(s->value));
    if (f->pending_pet != slot) return;
    if (s->value != f->pending_access) {
        // as before the command: may be left of a reading of the memory it interrupted
        if (unchanged) return;
        fail_pet(f, "the flap reported another access");
        return;
    }
    f->pending_pet = 0;
    snprintf(f->cmd_status, sizeof f->cmd_status, "confirmed");
    publish(f, FLAP_PUB_LOCK, 0);
}

// A setting which changes nothing is only acknowledged. It is confirmed if the hub knew
// the flap to be set so already; another answer than that is left to the timeout. True if
// the report is the acknowledgement of the command in flight.
static bool hear_bare_ack(flap_t *f, const uint8_t *b, size_t n)
{
    // the number of the key is that of the latest command sent: the one in flight
    if ((f->pending_target < 0 && !f->pending_pet) ||
        !rec_read_ack(&f->st.records.key, b, n, f->st.records.key.number)) {
        return false;
    }
    if (f->pending_pet) {
        const flap_access_t *a = access_of(f, f->pending_pet);
        int slot = f->pending_pet;
        if (f->pending_access == REC_DELETED) {
            // the flap only acknowledges a removal: the chip is no longer in its memory
            uint8_t target[REC_TARGET_LEN];
            if (a) {
                memcpy(target, a->target, sizeof target);
                forget_access(f, target);
            }
            f->pending_pet = 0;
            flog(f, "ACCESS: removed from the flap");
            publish(f, FLAP_PUB_PET, slot);
        } else {
            if (!a || a->access != f->pending_access) return true;
            f->pending_pet = 0;
            flog(f, "ACCESS: unchanged, %s", access_name(a->access));
            publish(f, FLAP_PUB_PET, slot);
        }
    } else {
        if (f->st.lock_mode != f->pending_target) return true;
        f->pending_target = -1;
        flog(f, "LOCK MODE unchanged: %s", flap_lock_name(f->st.lock_mode));
    }
    snprintf(f->cmd_status, sizeof f->cmd_status, "confirmed");
    publish(f, FLAP_PUB_LOCK, 0);
    return true;
}

static void learn_partial(flap_t *f);

// True if the report gives a setting, which the current key can read.
static bool hear_report(flap_t *f, const uint8_t *b, size_t n, flap_time_t t)
{
    if (t.valid) {
        rec_hear_report(&f->learn, b, n, t.utc);
        learn_partial(f);
    }
    rec_setting_t s;
    if (!rec_read_report(&f->st.records.key, b, n, &s)) return false;
    note_record_clock(f, &s, t);
    handle_setting_report(f, &s);
    return true;
}

static const char *cmd_type_name(uint8_t type)
{
    switch (type) {
    case REC_TIME: return "time (type 0x07)";
    case REC_REGISTER: return "register (type 0x09)";
    case REC_CURFEW: return "curfew (type 0x12)";
    default: {
        static char text[24];
        snprintf(text, sizeof text, "type 0x%02x", type);
        return text;
    }
    }
}

// Keeps a frame of an unfamiliar kind for flap_replay_pending, whether or not the command key
// reaches it yet. Returns its slot.
static unsigned remember(flap_t *f, const char *tag, const uint8_t *b, size_t n)
{
    unsigned i = f->pending.next++ % FLAP_PENDING_FRAMES;
    capture_frame_t *fr = &f->pending.frame[i];
    snprintf(fr->tag, sizeof fr->tag, "%s", tag);
    fr->len = n < CAPTURE_FRAME_MAX ? n : CAPTURE_FRAME_MAX;
    memcpy(fr->bytes, b, fr->len);
    f->pending.logged[i] = false;
    return i;
}

// The start of a curfew's first window, as far as bytes 22-24 go: the minute and the UTC hour.
static void curfew_window1_hint(const uint8_t *p, char *out, size_t outsz)
{
    unsigned minute = ((unsigned)(p[23] & 0x0f) << 2) | (p[22] >> 6 & 3);
    unsigned hour = (unsigned)(p[23] >> 4) | (p[24] & 1) << 4;
    snprintf(out, outsz, ", curfew window 1 start: %u:%02u UTC", hour, minute);
}

static void replay_partial(flap_t *f);

// A report may complete a decode-only key, without waiting for an acknowledgement that the other
// hub often sends in another session.
static void learn_partial(flap_t *f)
{
    rec_key_t key;
    if (!rec_partial_key(&f->learn, &key)) return;
    bool changed = !f->partial.valid || memcmp(f->partial.hdr, key.hdr, 2) || memcmp(f->partial.k, key.k, sizeof key.k);
    f->partial = key;
    if (!changed) return;
    flog(f, "Decode key (bytes 14-24 only) learnt for session %02x%02x", key.hdr[0], key.hdr[1]);
    replay_partial(f);
}

// Decodes a kept frame as far as the key reaches, for diagnosis, and logs it if it does. True if
// it did, so the caller can mark it logged.
static bool try_log(flap_t *f, const rec_key_t *key, const capture_frame_t *fr, const char *note)
{
    uint8_t p[REC_KEY_LEN];
    size_t m = !strcmp(fr->tag, "txcmd") ? rec_plain_command(key, fr->bytes, fr->len, p)
                                         : rec_plain(key, fr->bytes, fr->len, p);
    if (m <= 6) return false;
    char hex[2 * REC_KEY_LEN + 1];
    rec_to_hex(p + 4, m - 4, hex);
    char curfew[48] = { 0 };
    if (!strcmp(fr->tag, "txcmd") && p[6] == REC_CURFEW && m > 23) curfew_window1_hint(p, curfew, sizeof curfew);
    if (!strcmp(fr->tag, "txcmd")) {
        flog(f, "command %s (%u bytes)%s decoded up to byte %u: %s%s",
             cmd_type_name(p[6]), (unsigned)fr->len, note, (unsigned)(m - 1), hex, curfew);
    } else {
        flog(f, "flap answered (%u bytes)%s decoded up to byte %u: %s",
             (unsigned)fr->len, note, (unsigned)(m - 1), hex);
    }
    return true;
}

// The session's first report (session_open), decoded and logged once a key for it is known:
// cleared either way, since a session once gone is not coming back.
static void replay_session_open(flap_t *f)
{
    if (!f->session_open.pending) return;
    if (!f->st.records.key.valid || f->st.records.key.hdr[0] != f->session_open.hdr[0] ||
        f->st.records.key.hdr[1] != f->session_open.hdr[1]) {
        return;
    }
    uint8_t p[REC_KEY_LEN];
    char text[160];
    if (describe_report(f, f->session_open.bytes, f->session_open.len, p, text, sizeof text)) {
        flog(f, "SESSION %02x%02x opened: %s", f->session_open.hdr[0], f->session_open.hdr[1], text);
    }
    f->session_open.pending = false;
}

void flap_replay_frame(flap_t *f, const uint8_t *frame, size_t n)
{
    if (f->ops.send_record) f->ops.send_record(f->ops.ctx, frame, n, false, true);
}

void flap_note_session_open(flap_t *f, const uint8_t *b, size_t n)
{
    if (n < 4 || n > sizeof f->session_open.bytes) return;
    if (f->session_open.pending && f->session_open.hdr[0] == b[2] && f->session_open.hdr[1] == b[3]) return;
    if (f->session_open.hdr[0] != b[2] || f->session_open.hdr[1] != b[3]) {
        // read or written in the session before: not to be shown as if it were of this one. A
        // reading still being retried cannot carry over either -- its command key was that
        // session's -- so abandon it rather than keep asking with a key the flap no longer knows.
        f->curfew_read.got = false;
        f->curfew_read.pending = false;
        f->curfew_read.queued = false;
        f->curfew_read.deadline_ms = 0;
        f->curfew_read.status[0] = '\0';
        if (!f->curfew_resolve.pending && !f->curfew_resolve.queued) f->curfew_resolve.status[0] = '\0';
        forget_curfew_write(f);
        f->dirty = true;
    }
    f->session_open.hdr[0] = b[2];
    f->session_open.hdr[1] = b[3];
    memcpy(f->session_open.bytes, b, n);
    f->session_open.len = n;
    f->session_open.pending = true;
    replay_session_open(f);    // a key already reaching this session, learnt before it opened
}

static void replay_partial(flap_t *f)
{
    if (!f->partial.valid) return;
    for (int i = 0; i < FLAP_PENDING_FRAMES; i++) {
        if (!f->pending.logged[i] && f->pending.frame[i].len &&
            try_log(f, &f->partial, &f->pending.frame[i], " (replayed, partial key: bytes 9-13 unreliable)")) {
            f->pending.logged[i] = true;
        }
    }
}

// A key just learnt or renewed may explain frames kept earlier, from before the session it is
// of was known: the session of a curfew often rotates before the hub happens to send a plain
// setting to learn from.
static void replay_pending(flap_t *f)
{
    const rec_key_t *key = &f->st.records.key;
    if (!key->valid) return;
    for (int i = 0; i < FLAP_PENDING_FRAMES; i++) {
        if (!f->pending.logged[i] && f->pending.frame[i].len &&
            try_log(f, key, &f->pending.frame[i], " (replayed)")) {
            f->pending.logged[i] = true;
        }
    }
}

void flap_hear_command(flap_t *f, const uint8_t *b, size_t n, flap_time_t t)
{
    if (!t.valid) return;
    rec_key_t *current = &f->st.records.key, key;
    rec_setting_t s;
    if (rec_hear_command(&f->learn, b, n, t.utc, &key)) {
        bool changed = !current->valid || memcmp(current->hdr, key.hdr, 2) ||
                       memcmp(current->k, key.k, sizeof key.k);
        // the numbers go on from the highest one heard or sent
        if (current->valid && current->number > key.number) key.number = current->number;
        *current = key;
        f->dirty = true;
        if (changed) flog(f, "Command key learnt for session %02x%02x", key.hdr[0], key.hdr[1]);
        // the setting which taught it tells where the flap keeps its chip
        if (rec_read_command(current, f->learn.setting, REC_SETTING_LEN, &s)) note_access(f, &s);
        publish(f, FLAP_PUB_ALL, 0);
        replay_pending(f);
        replay_session_open(f);
    } else if (rec_read_command(current, b, n, &s)) {
        if (s.number > current->number) current->number = s.number;
        f->dirty = true;
        note_access(f, &s);
    } else {
        uint16_t number;
        // rec_read_command cannot parse a curfew write (wrong length): without this, the
        // official hub's own curfew writes would never advance key->number, which a write of
        // ours then repeats or falls behind, and the flap drops it as already seen
        if (rec_peek_curfew_number(current, b, n, &number)) flap_record_number_used(f, number);
        // a command of a kind nothing above reads: kept for diagnosis (a curfew, say), decoded
        // right away if the key already reaches it, or later by replay_pending otherwise
        unsigned i = remember(f, "txcmd", b, n);
        if (current->valid && try_log(f, current, &f->pending.frame[i], "")) {
            f->pending.logged[i] = true;
        } else if (f->partial.valid &&
                   try_log(f, &f->partial, &f->pending.frame[i], " (partial key: bytes 9-13 unreliable)")) {
            f->pending.logged[i] = true;
        }
    }
}

void flap_record_number_used(flap_t *f, uint16_t number)
{
    rec_key_t *key = &f->st.records.key;
    if (key->valid && number > key->number) {
        key->number = number;
        f->dirty = true;
    }
}

bool flap_solve_further(flap_t *f, const capture_frame_t *frames, int n)
{
    bool solved = false;
    // a curfew write actually sent, with its entries known some other way: reaches bytes 22
    // upward straight away (rec_learn_curfew_write), earlier than anything below ever can
    if (f->curfew_resolve.known) {
        for (int i = 0; i < n; i++) {
            if (strcmp(frames[i].tag, "txcmd") || frames[i].len != REC_CURFEW_LEN) continue;
            int added = rec_learn_curfew_write(&f->deep.key, &f->st.records.key, frames[i].bytes,
                                               frames[i].len, f->curfew_resolve.entries);
            if (added == 0) {
                const uint8_t *b = frames[i].bytes;
                const rec_key_t *k = &f->st.records.key;
                flog(f, "DEEP KEY: curfew write not learned: hdr %02x%02x vs session %02x%02x",
                     (uint8_t)(b[2] ^ 0x07), b[3], k->hdr[0], k->hdr[1]);
                continue;
            }
            if (added < 0) {
                flog(f, "DEEP KEY: curfew write disagreed with the entries given -- the wrong table");
                continue;
            }
            solved = true;
            snprintf(f->deep.status, sizeof f->deep.status,
                     "solved %d more byte%s of the entries from its own curfew write",
                     added, added == 1 ? "" : "s");
            flog(f, "DEEP KEY: %s", f->deep.status);
        }
    }
    // the setting itself: the longest command of the hub kept, since an ordinary one (an
    // acknowledgement, a request, a setting the command key already reaches) is always shorter
    int si = -1;
    for (int i = 0; i < n; i++) {
        if (!strcmp(frames[i].tag, "txcmd") && (si < 0 || frames[i].len > frames[si].len)) si = i;
    }
    // the report starting with the same record, one byte further, possibly running on with
    // other records besides (wherever it falls: the hub's own ordinary commands, acknowledging
    // the flap's other reports or polling its state, come and go around it)
    int ri = -1;
    for (int i = si + 1; si >= 0 && i < n; i++) {
        if (!strcmp(frames[i].tag, "data") && frames[i].len >= frames[si].len + 1) { ri = i; break; }
    }
    // the acknowledgement of that report: itself a command, sent the same way, of the fixed
    // length every acknowledgement has
    int ai = -1;
    for (int i = ri + 1; ri >= 0 && i < n; i++) {
        if (!strcmp(frames[i].tag, "txcmd") && frames[i].len == REC_ACK_LEN) { ai = i; break; }
    }
    if (si < 0 || ri < 0 || ai < 0) {
        if (!solved) {
            snprintf(f->deep.status, sizeof f->deep.status,
                     "capture incomplete: a command, its report and its acknowledgement are needed");
        }
        return solved;
    }
    const capture_frame_t *s = &frames[si], *r = &frames[ri], *a = &frames[ai];
    rec_deep_key_t key;
    uint8_t type;
    if (!rec_solve_further(s->bytes, s->len, s->at, r->bytes, r->len, r->at,
                           a->bytes, a->len, a->at, &key, &type)) {
        if (!solved) snprintf(f->deep.status, sizeof f->deep.status, "could not solve: the capture does not fit a command");
        return solved;
    }
    // a shorter command solved from this same session must not undo a longer one already known,
    // nor the curfew entries above (or an earlier rec_jump_curfew_key): kept as they stand, only
    // replaced by one that itself reaches further
    bool same = f->deep.key.valid && f->deep.key.hdr[0] == key.hdr[0] && f->deep.key.hdr[1] == key.hdr[1];
    if (same && f->deep.key.reach >= key.reach) {
        memcpy(&key, &f->deep.key, sizeof key);
    } else if (same) {
        key.entries_at = f->deep.key.entries_at;
        key.entries_known = f->deep.key.entries_known;
    }
    f->deep.key = key;
    f->deep.type = type;
    snprintf(f->deep.status, sizeof f->deep.status, "key known up to byte %u of command type 0x%02x",
             key.reach - 1u, type);
    flog(f, "DEEP KEY: %s", f->deep.status);
    // a curfew write read with a key found from the report alone, not from assumed entries: shows
    // the constants beside the times (+2, +3, +6, +7 of each entry), to settle what the hub writes
    if (type == REC_CURFEW && s->len == REC_CURFEW_LEN && key.reach >= REC_CURFEW_LEN - 1) {
        uint8_t plain[REC_CURFEW_LEN];
        for (size_t i = 14; i < REC_CURFEW_LEN - 1; i++) plain[i] = s->bytes[i] ^ key.k[i];
        char hex[2 * REC_CURFEW_LEN + 1];
        rec_to_hex(plain + 14, REC_CURFEW_LEN - 15, hex);
        flog(f, "DEEP KEY: curfew write plain bytes 14..57: %s", hex);
    }
    return true;
}

void flap_refuse_access(flap_t *f, int slot, int access, const char *reason)
{
    if (!flap_pet_known(f, slot) || access < 0 || access >= FLAP_ACCESS_COUNT) return;
    report_pet_failure(f, slot, ACCESS_VALUES[access], reason);
}

// Sends the setting of that value for the chip of a pet: an access, or its removal. Returns
// whether it has to wait for the command in flight, if it may.
static bool request_chip(flap_t *f, int slot, uint8_t access, bool may_wait, int64_t now_ms)
{
    if (f->pending_pet == slot && f->pending_access == access) return false;    // already on its way
    const flap_access_t *a = access_of(f, slot);
    const char *why = NULL;
    rec_setting_t s = { .value = access };
    if (!f->st.records.key.valid) {
        why = "no command key: capture it in listening mode";
    } else if (!a) {
        why = "the flap has not told where it keeps this chip";
    } else {
        memcpy(s.target, a->target, REC_TARGET_LEN);
        s.place = a->place;
        why = send_setting(f, &s, now_ms);
    }
    if (why == BUSY && may_wait) return true;
    if (why) {
        report_pet_failure(f, slot, access, why);
        return false;
    }
    f->pending_pet = slot;
    f->pending_access = access;
    f->pet_deadline_ms = now_ms + FLAP_REC_TIMEOUT_MS;
    char pet[FLAP_NAME_LEN];
    flap_pet_name(f, slot, pet, sizeof pet);
    if (access == REC_DELETED) snprintf(f->cmd_status, sizeof f->cmd_status, "removing %s from the flap", pet);
    else snprintf(f->cmd_status, sizeof f->cmd_status, "sending %s %s", pet, access_name(access));
    publish(f, FLAP_PUB_LOCK, 0);
    return false;
}

void flap_request_access(flap_t *f, int slot, int mode, int64_t now_ms)
{
    if (!flap_pet_known(f, slot) || mode < 0 || mode >= FLAP_ACCESS_COUNT) return;
    f->waiting.access[slot - 1] = 0;
    if (f->failure.slot == slot) f->failure.access[0] = '\0';
    // no access waits for the removal of the same chip
    bool may_wait = !(f->pending_pet == slot && f->pending_access == REC_DELETED);
    if (!request_chip(f, slot, ACCESS_VALUES[mode], may_wait, now_ms)) return;
    f->waiting.access[slot - 1] = (uint8_t)(mode + 1);
    f->waiting.access_until_ms[slot - 1] = now_ms + FLAP_WAIT_MS;
    flog(f, "ACCESS: slot %d %s waits for the command in flight", slot, flap_access_name(mode));
    show_waiting(f, BUSY);
}

flap_change_t flap_access_change(const flap_t *f, int slot, int *to)
{
    if (slot < 1 || slot > FLAP_MAX_PETS) return FLAP_CHANGE_NONE;
    if (f->waiting.access[slot - 1]) {      // the latest wish
        *to = f->waiting.access[slot - 1] - 1;
        return FLAP_CHANGE_WAITING;
    }
    if (f->pending_pet != slot) return FLAP_CHANGE_NONE;
    *to = access_of_value(f->pending_access);
    return f->sent.acked ? FLAP_CHANGE_RECEIVED : FLAP_CHANGE_SENDING;
}

flap_change_t flap_lock_change(const flap_t *f, int *to)
{
    if (f->waiting.lock) {
        *to = f->waiting.mode;
        return FLAP_CHANGE_WAITING;
    }
    if (f->pending_target < 0) return FLAP_CHANGE_NONE;
    *to = f->pending_target;
    return f->sent.acked ? FLAP_CHANGE_RECEIVED : FLAP_CHANGE_SENDING;
}

const char *flap_change_name(flap_change_t change)
{
    switch (change) {
    case FLAP_CHANGE_WAITING:  return "waiting";
    case FLAP_CHANGE_SENDING:  return "sending";
    case FLAP_CHANGE_RECEIVED: return "received";
    default:                   return NULL;
    }
}

const char *flap_access_failure(const flap_t *f, int slot)
{
    if (!f->failure.access[0] || f->failure.slot != slot) return NULL;
    // changed since: it was confirmed late
    return flap_pet_access(f, slot) == f->failure.access_was ? f->failure.access : NULL;
}

const char *flap_lock_failure(const flap_t *f)
{
    return f->failure.lock[0] && f->st.lock_mode == f->failure.lock_was ? f->failure.lock : NULL;
}

void flap_refuse_removal(flap_t *f, int slot, const char *reason)
{
    if (flap_pet_known(f, slot)) report_pet_failure(f, slot, REC_DELETED, reason);
}

void flap_request_removal(flap_t *f, int slot, int64_t now_ms)
{
    if (!flap_pet_known(f, slot)) return;
    f->waiting.access[slot - 1] = 0;
    if (f->failure.slot == slot) f->failure.access[0] = '\0';
    request_chip(f, slot, REC_DELETED, false, now_ms);
}

// ---- flap clock synchronisation ----

static void clock_abort(flap_t *f, const char *reason)
{
    f->clock.step = 0;
    flog(f, "Flap clock synchronisation interrupted: %s", reason);
}

static bool clock_write(flap_t *f, uint16_t reg, uint8_t value, int64_t now_ms)
{
    f->clock.acked = false;
    f->clock.deadline_ms = now_ms + FLAP_CMD_TIMEOUT_MS;
    return f->ops.write_register && f->ops.write_register(f->ops.ctx, reg, value);
}

// The minute is written first: the flap cannot roll over to the next hour right after.
static void clock_tick(flap_t *f, flap_time_t t, int64_t now_ms)
{
    // A flap using records keeps its clock over records (see flap_set_time / the KS_CLOCK step), not
    // the registers written below; those writes it never acknowledges, so attempting them only times
    // out and retries. Leave its clock to the record path, as flap_write_curfew leaves its curfew.
    if (f->st.records.key.valid) return;
    if (f->clock.step) {
        if (!f->clock.acked) {
            if (now_ms >= f->clock.deadline_ms) clock_abort(f, "no answer from the flap");
        } else if (f->clock.step == 1) {
            if (t.valid && clock_write(f, FLAP_REG_HOUR, t.hour, now_ms)) f->clock.step = 2;
            else clock_abort(f, "cannot write the hour");
        } else {
            f->clock.step = 0;
            f->clock.synced = true;
            f->clock.synced_ms = now_ms;
            f->clock.dst = t.dst;
            f->clock.flap_wrong = false;
            snprintf(f->clock.synced_at, sizeof f->clock.synced_at, "%02u:%02u:%02u",
                     t.hour % 100u, t.min % 100u, t.sec % 100u);
            flog(f, "Flap clock synchronised at %s", f->clock.synced_at);
        }
        return;
    }
    if (!t.valid || !flap_key_proven(f) || f->pending_target >= 0 || f->schedule.step ||
        now_ms < f->clock.next_ms) {
        return;
    }
    if (t.min < 1 || t.min >= 58 || t.sec >= 45) return;    // keep clear of the hour change
    int64_t since = now_ms - f->clock.synced_ms;
    bool due = !f->clock.synced || since >= FLAP_CLOCK_PERIOD_MS || t.dst != f->clock.dst ||
               (f->clock.flap_wrong && since >= FLAP_CLOCK_WRONG_MS);
    if (!due) return;
    if (clock_write(f, FLAP_REG_MINUTE, t.min, now_ms)) {
        f->clock.step = 1;
        f->clock.next_ms = now_ms + FLAP_CLOCK_RETRY_MS;
    } else {
        f->clock.next_ms = now_ms + FLAP_CLOCK_BUSY_MS;
    }
}

// ---- curfew kept by the flap ----

static void schedule_fail(flap_t *f, const char *reason)
{
    f->schedule.step = 0;
    f->schedule.enable = false;
    snprintf(f->cmd_status, sizeof f->cmd_status, "failed: %s", reason);
    flog(f, "CURFEW times not written: %s", reason);
    if (f->ops.command_failed) f->ops.command_failed(f->ops.ctx, "curfew times", reason);
    publish(f, FLAP_PUB_LOCK, 0);
}

// Sends the write of the present step: the four times, then the state turning the curfew on.
static bool schedule_send(flap_t *f, int64_t now_ms)
{
    uint16_t lock = f->schedule.lock_min, unlock = f->schedule.unlock_min;
    const uint8_t times[4] = {
        (uint8_t)(lock / 60), (uint8_t)(lock % 60), (uint8_t)(unlock / 60), (uint8_t)(unlock % 60)
    };
    unsigned i = f->schedule.step - 1u;
    uint16_t reg = i < 4 ? (uint16_t)(FLAP_REG_LOCK_HOUR + i) : FLAP_REG_CURFEW;
    uint8_t value = i < 4 ? times[i] : FLAP_CURFEW_STATE_ON;
    f->schedule.acked = false;
    f->schedule.deadline_ms = now_ms + FLAP_CMD_TIMEOUT_MS;
    return f->ops.write_register && f->ops.write_register(f->ops.ctx, reg, value);
}

void flap_write_curfew(flap_t *f, int64_t now_ms)
{
    // while writing, the times of cfg are compared at the end
    if (f->st.records.key.valid || f->schedule.step) return;
    if (!flap_key_verified(f)) {
        schedule_fail(f, "waiting for key verification");
        return;
    }
    if (f->pending_target >= 0 || f->clock.step) {
        schedule_fail(f, "another command is waiting");
        return;
    }
    f->schedule.lock_min = f->cfg.fallback_lock_min;
    f->schedule.unlock_min = f->cfg.fallback_unlock_min;
    f->schedule.step = 1;
    if (!schedule_send(f, now_ms)) {
        schedule_fail(f, "the radio cannot send them now");
        return;
    }
    snprintf(f->cmd_status, sizeof f->cmd_status, "sending curfew times");
    publish(f, FLAP_PUB_LOCK, 0);
}

static void schedule_tick(flap_t *f, int64_t now_ms)
{
    if (!f->schedule.step) return;
    if (!f->schedule.acked) {
        if (now_ms >= f->schedule.deadline_ms) schedule_fail(f, "no answer from the flap");
        return;
    }
    if (f->schedule.step < (f->schedule.enable ? 5 : 4)) {
        f->schedule.step++;
        if (!schedule_send(f, now_ms)) schedule_fail(f, "the radio cannot send them now");
        return;
    }
    f->schedule.step = 0;
    if (f->schedule.lock_min != f->cfg.fallback_lock_min ||
        f->schedule.unlock_min != f->cfg.fallback_unlock_min) {
        flap_write_curfew(f, now_ms);       // saved again meanwhile
        return;
    }
    snprintf(f->cmd_status, sizeof f->cmd_status, "curfew times written");
    flog(f, "CURFEW times written into the flap");
    publish(f, FLAP_PUB_LOCK, 0);
    if (f->schedule.enable) {
        f->schedule.enable = false;
        flap_request_lock(f, FLAP_LOCK_CURFEW, now_ms);
    }
}

// ---- commands ----

void flap_command_progress(flap_t *f, bool acked)
{
    // a write of the clock or of the curfew is not a lock command: leave its status alone
    if (f->clock.step) {
        if (acked) f->clock.acked = true;
        return;
    }
    if (f->schedule.step) {
        if (acked) f->schedule.acked = true;
        return;
    }
    if (acked) f->refuses = false;
    if (acked) f->sent.acked = true;
    else f->sent.count++;
    if (f->st.records.key.valid && f->pending_target < 0 && !f->pending_pet) return;     // e.g. the clock set by the hub itself
    snprintf(f->cmd_status, sizeof f->cmd_status, "%s", acked ? "acked" : "transmitted");
    publish(f, FLAP_PUB_LOCK, 0);
}

void flap_request_lock(flap_t *f, int mode, int64_t now_ms)
{
    if (mode < 0 || mode >= FLAP_LOCK_COUNT) return;
    f->failure.lock[0] = '\0';
    if (f->clock.step) clock_abort(f, "a lock command takes priority");
    if (f->schedule.step) {
        if (mode == FLAP_LOCK_CURFEW) {
            f->schedule.enable = true;      // once its times are written
            return;
        }
        schedule_fail(f, "a lock command takes priority");
    }
    if (f->st.records.key.valid) {      // a flap using records
        if (mode == FLAP_LOCK_CURFEW) {
            flap_request_curfew(f, true, now_ms);
            return;
        }
        f->waiting.lock = false;
        // asked again while on its way
        if (mode == f->pending_target) return;
        const char *why = send_lock_setting(f, mode, now_ms);
        if (why == BUSY) {
            f->waiting.lock = true;
            f->waiting.mode = mode;
            f->waiting.lock_until_ms = now_ms + FLAP_WAIT_MS;
            flog(f, "LOCK MODE: %s waits for the command in flight", flap_lock_name(mode));
            show_waiting(f, BUSY);
            return;
        }
        if (why) {
            reject_cmd(f, why, mode);
            return;
        }
        set_hub_curfew(f, false);       // a mode chosen by hand ends the curfew
        return;
    }
    if (!flap_key_verified(f)) {
        fail_cmd(f, "waiting for key verification", mode);
        return;
    }
    f->pending_target = mode;
    f->pending_deadline_ms = now_ms + FLAP_CMD_TIMEOUT_MS;
    memset(&f->sent, 0, sizeof f->sent);
    snprintf(f->cmd_status, sizeof f->cmd_status, "sending %s", flap_lock_name(mode));
    if (!f->ops.send_lock || !f->ops.send_lock(f->ops.ctx, mode)) {
        fail_cmd(f, "session key not set on the radio", mode);
        return;
    }
    publish(f, FLAP_PUB_LOCK, 0);
}

void flap_refuse_lock(flap_t *f, int mode, const char *reason)
{
    if (mode >= 0 && mode < FLAP_LOCK_COUNT) fail_cmd(f, reason, mode);
}

// Gives up a command which the flap has not acknowledged any time it was sent.
static void unacknowledged_tick(flap_t *f, int64_t now_ms)
{
    if (!f->st.records.key.valid || f->sent.acked || f->sent.count < FLAP_REC_SENDS) return;
    if (f->pending_target < 0 && !f->pending_pet && !f->time_set.pending) return;
    if (!f->sent.give_up_ms) f->sent.give_up_ms = now_ms + FLAP_ACK_WAIT_MS;
    if (now_ms < f->sent.give_up_ms) return;
    f->refuses = true;
    if (f->pending_pet) fail_pet(f, "no answer from the flap");
    if (f->pending_target >= 0) fail_cmd(f, "no answer from the flap", -1);
    if (f->time_set.pending) f->time_set.deadline_ms = now_ms;      // reported below
}

static void waiting_lock(flap_t *f, int64_t now_ms)
{
    if (!f->waiting.lock) return;
    if (now_ms >= f->waiting.lock_until_ms) {
        f->waiting.lock = false;
        reject_cmd(f, BUSY, f->waiting.mode);
        return;
    }
    const char *why = send_lock_setting(f, f->waiting.mode, now_ms);
    if (why == BUSY) return;
    f->waiting.lock = false;
    if (why) reject_cmd(f, why, f->waiting.mode);
    else set_hub_curfew(f, false);      // as when it is sent at once
}

// Sends one of the requests that waited, once nothing else is in flight. The lock mode goes
// first: it holds for all the pets.
static void waiting_tick(flap_t *f, int64_t now_ms)
{
    waiting_lock(f, now_ms);
    for (int slot = 1; slot <= FLAP_MAX_PETS; slot++) {
        if (!f->waiting.access[slot - 1]) continue;
        int mode = f->waiting.access[slot - 1] - 1;
        bool late = now_ms >= f->waiting.access_until_ms[slot - 1];
        if (late) flap_refuse_access(f, slot, mode, BUSY);
        if (late || !request_chip(f, slot, ACCESS_VALUES[mode], true, now_ms)) f->waiting.access[slot - 1] = 0;
    }
}

void flap_tick(flap_t *f, flap_time_t t, int64_t now_ms)
{
    f->utc = t.valid ? t.utc : 0;
    assign_tick(f, now_ms);
    unacknowledged_tick(f, now_ms);
    if (f->pending_pet && now_ms >= f->pet_deadline_ms) fail_pet(f, "timeout waiting for flap");
    if (f->pending_target >= 0 && now_ms >= f->pending_deadline_ms) {
        char reason[64];
        snprintf(reason, sizeof reason, "timeout waiting for flap (%s)", flap_lock_name(f->pending_target));
        fail_cmd(f, reason, -1);
    }
    if (f->probe.pending && now_ms >= f->probe.deadline_ms) {
        f->probe.pending = false;
        flog(f, "STATE: no more answers logged");
        if (f->curfew_resolve.pending) {
            f->curfew_resolve.pending = false;
            snprintf(f->curfew_resolve.status, sizeof f->curfew_resolve.status, "failed: no answer from the flap");
            flog(f, "CURFEW KEY: %s", f->curfew_resolve.status);
        }
        if (f->curfew_read.pending) {
            f->curfew_read.pending = false;
            if (now_ms < f->curfew_read.deadline_ms) {
                // still within the window: ask again at the flap's next check-in (flap_tick below)
                f->curfew_read.queued = true;
                snprintf(f->curfew_read.status, sizeof f->curfew_read.status,
                         "the flap has not answered yet, still trying...");
            } else {
                f->curfew_read.deadline_ms = 0;
                snprintf(f->curfew_read.status, sizeof f->curfew_read.status,
                         "failed: no answer from the flap in ten minutes");
            }
        }
    }
    if (f->time_set.pending && now_ms >= f->time_set.deadline_ms) {
        f->time_set.pending = false;
        snprintf(f->time_set.status, sizeof f->time_set.status, "failed: no answer from the flap");
        flog(f, "TIME: %s", f->time_set.status);
    }
    if (f->curfew_write.pending && now_ms >= f->curfew_write.deadline_ms) {
        f->curfew_write.pending = false;
        snprintf(f->curfew_write.status, sizeof f->curfew_write.status, "failed: no answer from the flap");
        flog(f, "CURFEW WRITE: %s", f->curfew_write.status);
    }
    waiting_tick(f, now_ms);
    assign_auto_tick(f, now_ms);
    // whatever was in the way of a queued curfew read, resolve or write may have just cleared above
    if (f->curfew_read.queued && !flap_command_in_flight(f)) {
        read_curfew(f, now_ms);
    }
    if (f->curfew_resolve.queued && !flap_busy_briefly(f)) {
        flap_resolve_curfew_key(f, f->curfew_resolve.entries, now_ms);
    }
    if (f->curfew_write.queued && !flap_command_in_flight(f)) {
        flap_write_curfew_memory(f, f->curfew_write.entries, now_ms);
    }
    if (f->curfew_chain.active) chain_tick(f, now_ms);
    schedule_tick(f, now_ms);
    clock_tick(f, t, now_ms);
    curfew_tick(f, t, now_ms);
    list_tick(f, t, now_ms);
    if (f->ops.sync_key) {
        const rec_key_t *key = &f->st.records.key;
        f->ops.sync_key(f->ops.ctx, key->k, key->number, key->valid);
    }
}

// ---- pets ----

static void format_time(char out[9], flap_time_t t)
{
    if (t.valid) snprintf(out, 9, "%02u:%02u:%02u", t.hour % 100u, t.min % 100u, t.sec % 100u);
    else out[0] = '\0';
}

static void set_location(flap_t *f, int slot, flap_location_t loc, flap_time_t t)
{
    f->st.location[slot - 1] = (uint8_t)loc;
    format_time(f->st.since[slot - 1], t);
    f->dirty = true;
}

// A location given by the user instead of the flap; what names the action in the log.
static void correct_location(flap_t *f, int slot, flap_location_t loc, flap_time_t t, const char *what)
{
    set_location(f, slot, loc, t);
    char pet[FLAP_NAME_LEN];
    flap_pet_name(f, slot, pet, sizeof pet);
    flog(f, "MANUAL %s: %s -> %s", what, pet, flap_location_name(loc));
}

bool flap_set_pet_location(flap_t *f, int slot, int location, flap_time_t t)
{
    if (!flap_pet_known(f, slot) || (location != FLAP_LOC_INSIDE && location != FLAP_LOC_OUTSIDE)) return false;
    // an unchanged location keeps its time
    if (f->st.location[slot - 1] != location) correct_location(f, slot, (flap_location_t)location, t, "SET");
    publish(f, FLAP_PUB_PET, slot);
    return true;
}

// read: the flap told the direction itself (command key), so the lock mode and the curfew
// do not question it.
static void emit_pet(flap_t *f, flap_time_t t, flap_dir_t dir, int slot, const char *flap_time, bool read)
{
    bool inferred = false;
    int lock = f->st.lock_mode;
    if (!read && dir == FLAP_DIR_OUT && flap_in_curfew(f, t) &&
        (lock == FLAP_LOCK_CURFEW || lock == FLAP_LOCK_KEEP_IN || lock == FLAP_LOCK_LOCKED)) {
        dir = FLAP_DIR_TRIED_OUT;
    }
    if (slot == 0) {
        flap_location_t want = dir == FLAP_DIR_IN ? FLAP_LOC_OUTSIDE : FLAP_LOC_INSIDE;
        int found = 0, candidate = 0, known = 0;
        for (int i = 0; i < FLAP_MAX_PETS; i++) {
            if (flap_pet_known(f, i + 1)) known++;
            if (f->st.location[i] == want) { found++; candidate = i + 1; }
        }
        if (found == 1) {
            slot = candidate;
            inferred = true;
        } else if (dir == FLAP_DIR_OUT) {
            int cap = known > 1 ? known : 1;
            if (f->pending_unknown_exits < cap) f->pending_unknown_exits++;
        }
    }
    bool moved = slot >= 1 && slot <= FLAP_MAX_PETS && (dir == FLAP_DIR_IN || dir == FLAP_DIR_OUT);
    if (moved) set_location(f, slot, dir == FLAP_DIR_OUT ? FLAP_LOC_OUTSIDE : FLAP_LOC_INSIDE, t);

    flap_event_t *ev = &f->st.last_event;
    memset(ev, 0, sizeof *ev);
    ev->slot = (uint8_t)slot;
    ev->dir = (uint8_t)dir;
    ev->inferred = inferred;
    snprintf(ev->flap_time, sizeof ev->flap_time, "%s", flap_time);
    format_time(ev->time, t);
    f->st.has_event = true;
    f->dirty = true;

    char text[80];
    flap_format_event(f, ev, text, sizeof text);
    flog(f, "EVENT: %s (flap %s%s)", text, ev->flap_time, inferred ? ", inferred" : "");
    publish(f, FLAP_PUB_EVENT, slot);
    if (moved) publish(f, FLAP_PUB_PET, slot);
}

// ---- long reports ----

static bool is_long_report(size_t n)
{
    return n >= LONG_HEADER + LONG_RECORD + 1 && (n - LONG_HEADER - 1) % LONG_RECORD == 0;
}

static bool is_blank(const uint8_t number[FLAP_CHIP_LEN])
{
    static const uint8_t none[FLAP_CHIP_LEN];
    return !memcmp(number, none, FLAP_CHIP_LEN);
}

static int slot_of_number(const flap_t *f, const uint8_t number[FLAP_CHIP_LEN])
{
    for (int i = 0; i < FLAP_MAX_PETS; i++) {
        if ((f->cfg.numbered & BIT_(i)) && !memcmp(f->cfg.numbers[i], number, FLAP_CHIP_LEN)) return i + 1;
    }
    return 0;
}

bool flap_passage_number(const flap_t *f, const flap_passage_t *p, uint8_t number[FLAP_CHIP_LEN])
{
    if (p->chip_read) {
        memcpy(number, p->chip, FLAP_CHIP_LEN);
        return true;
    }
    const flap_chip_key_t *k = &f->st.chip_key;
    if (memcmp(k->hdr, p->hdr, 2) || !(k->known & BIT_(p->pos))) return false;
    for (int i = 0; i < FLAP_CHIP_LEN; i++) number[i] = p->chip[i] ^ k->key[p->pos][i];
    return true;
}

int flap_passage_slot(const flap_t *f, const flap_passage_t *p)
{
    uint8_t number[FLAP_CHIP_LEN];
    if (!flap_passage_number(f, p, number)) return 0;
    return is_blank(number) ? FLAP_NOT_A_PET : slot_of_number(f, number);
}

// The direction bytes of a passage in the clear (REC_WENT_OUT...), from the calibration of
// its position: going out is zero, so what was received then is their key. False without it.
static bool calibrated_way(const flap_t *f, const flap_passage_t *p, unsigned *way)
{
    const flap_calib_t *c = &f->st.calib;
    if (memcmp(c->hdr, p->hdr, 2) || !(c->out_known & BIT_(p->pos))) return false;
    const uint8_t *out = c->out[p->pos];
    *way = (unsigned)((p->code[0] ^ out[0]) << 8 | (p->code[1] ^ out[1]));
    return true;
}

// What direction bytes in the clear tell, -1 for a record without a chip: another value
// still tells that the pet did not go through.
static int dir_of_way(unsigned way)
{
    switch (way) {
    case REC_WENT_OUT:   return FLAP_DIR_OUT;
    case REC_CAME_IN:    return FLAP_DIR_IN;
    case REC_STAYED_IN:  return FLAP_DIR_STAYED_IN;
    case REC_STAYED_OUT: return FLAP_DIR_STAYED_OUT;
    default:             return (way & 0xff) == REC_NO_CHIP ? -1 : FLAP_DIR_NOT_THROUGH;
    }
}

int flap_passage_dir(const flap_t *f, const flap_passage_t *p)
{
    if (p->dir_read) return p->dir;
    unsigned way;
    return calibrated_way(f, p, &way) ? dir_of_way(way) : -1;
}

static bool is_pet(int slot)
{
    return slot >= 1 && slot <= FLAP_MAX_PETS;
}

static const flap_passage_t *passage_by_id(const flap_t *f, uint32_t id)
{
    for (int i = 0; i < FLAP_PASSAGES && id; i++) {
        if (f->passages[i].id == id) return &f->passages[i];
    }
    return NULL;
}

// The calibration of the session of p, emptied first if it belonged to another session.
static flap_calib_t *calib_for(flap_t *f, const flap_passage_t *p)
{
    flap_calib_t *c = &f->st.calib;
    if (memcmp(c->hdr, p->hdr, 2)) {
        memset(c, 0, sizeof *c);
        memcpy(c->hdr, p->hdr, 2);
    }
    f->dirty = true;
    return c;
}

// Gives a chip number to a pet slot and takes it away from any other.
static void set_number(flap_t *f, int slot, const uint8_t number[FLAP_CHIP_LEN])
{
    uint8_t copy[FLAP_CHIP_LEN];
    memcpy(copy, number, FLAP_CHIP_LEN);    // number may lie in what is cleared below
    for (int i = 0; i < FLAP_MAX_PETS; i++) {
        if ((f->cfg.numbered & BIT_(i)) && !memcmp(f->cfg.numbers[i], copy, FLAP_CHIP_LEN)) {
            f->cfg.numbered &= (uint8_t)~BIT_(i);
            memset(f->cfg.numbers[i], 0, FLAP_CHIP_LEN);
        }
    }
    memcpy(f->cfg.numbers[slot - 1], copy, FLAP_CHIP_LEN);
    f->cfg.numbered |= (uint8_t)BIT_(slot - 1);
    f->cfg_dirty = true;
}

bool flap_label_passage(flap_t *f, uint32_t id, flap_dir_t dir)
{
    const flap_passage_t *p = passage_by_id(f, id);
    unsigned way;
    switch (dir) {
    case FLAP_DIR_OUT:        way = REC_WENT_OUT; break;
    case FLAP_DIR_IN:         way = REC_CAME_IN; break;
    case FLAP_DIR_STAYED_IN:  way = REC_STAYED_IN; break;
    case FLAP_DIR_STAYED_OUT: way = REC_STAYED_OUT; break;
    default:                  return false;
    }
    // other records have direction bytes that mean nothing: they must not calibrate
    if (!p || flap_passage_dir(f, p) >= 0 || !is_pet(flap_passage_slot(f, p))) return false;
    flap_calib_t *c = calib_for(f, p);
    // going out is zero: its value is the key of the direction bytes
    c->out[p->pos][0] = p->code[0] ^ (uint8_t)(way >> 8);
    c->out[p->pos][1] = p->code[1] ^ (uint8_t)way;
    c->out_known |= (uint8_t)BIT_(p->pos);
    flog(f, "Passage %u told as %s: direction of record %u calibrated", (unsigned)id, flap_dir_name(dir),
         p->pos + 1u);
    return true;
}

// Remembers the chip values of the session, to find the key of their position.
static void note_chip(flap_t *f, const flap_passage_t *p)
{
    if (memcmp(f->seen_hdr, p->hdr, 2)) {
        memset(f->seen, 0, sizeof f->seen);
        memcpy(f->seen_hdr, p->hdr, 2);
    }
    flap_seen_t *set = f->seen[p->pos], *entry = NULL;
    for (int i = 0; i < FLAP_SEEN_CHIPS && !entry; i++) {
        if (set[i].count && !memcmp(set[i].chip, p->chip, FLAP_CHIP_LEN)) entry = &set[i];
    }
    if (!entry) {       // replaces the least frequent value, the oldest of those
        entry = &set[0];
        for (int i = 1; i < FLAP_SEEN_CHIPS; i++) {
            if (set[i].count < entry->count || (set[i].count == entry->count && set[i].last < entry->last)) {
                entry = &set[i];
            }
        }
        memset(entry, 0, sizeof *entry);
        memcpy(entry->chip, p->chip, FLAP_CHIP_LEN);
        memcpy(entry->code, p->code, 2);
    } else if (memcmp(entry->code, p->code, 2)) {
        entry->code_varies = true;
    }
    if (entry->count < UINT16_MAX) entry->count++;
    entry->last = p->id;
}

// How many values of a position are configured chip numbers if `blank` means "no chip".
static int key_score(const flap_t *f, unsigned pos, const uint8_t blank[FLAP_CHIP_LEN])
{
    int score = 0;
    for (int i = 0; i < FLAP_SEEN_CHIPS; i++) {
        const flap_seen_t *v = &f->seen[pos][i];
        if (!v->count) continue;
        uint8_t number[FLAP_CHIP_LEN];
        for (int j = 0; j < FLAP_CHIP_LEN; j++) number[j] = v->chip[j] ^ blank[j];
        if (slot_of_number(f, number)) score++;
    }
    return score;
}

// Whether bytes can be the number of a pet microchip: it starts with the code of the home
// country, or of a manufacturer (900 to 998).
static bool plausible_microchip(const flap_t *f, const uint8_t number[FLAP_CHIP_LEN])
{
    unsigned country = (unsigned)(number[5] << 2 | number[4] >> 6);
    return number[5] && (country == f->cfg.home_country || (country >= 900 && country <= 998));
}

// Without configured numbers: how many other values would be microchip numbers if `blank`
// meant "no chip". Zero unless this is convincing: two of them, or only one while the blank
// value, which follows every passage, is clearly more frequent.
static int discovery_score(const flap_t *f, unsigned pos, const flap_seen_t *blank)
{
    int matches = 0;
    unsigned other = 0;
    for (int i = 0; i < FLAP_SEEN_CHIPS; i++) {
        const flap_seen_t *v = &f->seen[pos][i];
        if (!v->count || v == blank || v->count > blank->count) continue;
        uint8_t number[FLAP_CHIP_LEN];
        for (int j = 0; j < FLAP_CHIP_LEN; j++) number[j] = v->chip[j] ^ blank->chip[j];
        if (!plausible_microchip(f, number)) continue;
        matches++;
        other = v->count;
    }
    return matches >= 2 || (matches == 1 && blank->count >= other + 2) ? matches : 0;
}

static const flap_seen_t *discover_blank(const flap_t *f, unsigned pos)
{
    const flap_seen_t *best = NULL;
    int best_score = 0;
    for (int i = 0; i < FLAP_SEEN_CHIPS; i++) {
        const flap_seen_t *v = &f->seen[pos][i];
        int score = v->count && !v->code_varies ? discovery_score(f, pos, v) : 0;
        if (score && (!best || score > best_score || (score == best_score && v->count > best->count))) {
            best = v;
            best_score = score;
        }
    }
    return best;
}

// The direction bytes of a record without a chip are always the same (REC_NO_CHIP in its
// low byte, 02 02 in the clear), while a pet's change with each way it goes. Both are
// encrypted with the same key, so XORed together they give the pet's way in the clear, and
// its chip number. With a single pet the frequencies cannot tell the record without a chip
// (it follows each passage of that pet, so both values are as frequent): the value whose
// direction bytes have stayed the same while those of another value changed, and which turns
// that one into a microchip number going out or coming in, is the one without a chip.
#define BLANK_WAY 0x0202
static bool pet_way(unsigned way)
{
    return way == REC_WENT_OUT || way == REC_CAME_IN || way == REC_STAYED_IN || way == REC_STAYED_OUT;
}

// Whether v behaves as the record without a chip of its position: seen twice or more with
// the same direction bytes, while another value, which it turns into a microchip number
// going one way or another, came with different ones.
static bool blank_confirmed(const flap_t *f, unsigned pos, const flap_seen_t *v)
{
    if (v->count < 2 || v->code_varies) return false;
    for (int j = 0; j < FLAP_SEEN_CHIPS; j++) {
        const flap_seen_t *w = &f->seen[pos][j];
        if (w == v || !w->count || !w->code_varies) continue;
        uint8_t number[FLAP_CHIP_LEN];
        for (int k = 0; k < FLAP_CHIP_LEN; k++) number[k] = w->chip[k] ^ v->chip[k];
        unsigned way = (unsigned)((w->code[0] ^ v->code[0]) << 8 | (w->code[1] ^ v->code[1])) ^ BLANK_WAY;
        if (plausible_microchip(f, number) && pet_way(way)) return true;
    }
    return false;
}

static const flap_seen_t *blank_by_direction(const flap_t *f, unsigned pos)
{
    for (int i = 0; i < FLAP_SEEN_CHIPS; i++) {
        if (blank_confirmed(f, pos, &f->seen[pos][i])) return &f->seen[pos][i];
    }
    return NULL;
}

// Once the record without a chip of a position is known, its direction bytes are the key of
// the direction bytes there too: the passages of that position are read without being told.
// Returns true if the calibration has just been set.
static bool calibrate_from_blank(flap_t *f, const flap_passage_t *p)
{
    const flap_chip_key_t *k = &f->st.chip_key;
    const flap_calib_t *c = &f->st.calib;
    unsigned pos = p->pos;
    if (memcmp(k->hdr, p->hdr, 2) || !(k->known & BIT_(pos)) || memcmp(f->seen_hdr, p->hdr, 2)) return false;
    if (!memcmp(c->hdr, p->hdr, 2) && (c->out_known & BIT_(pos))) return false;
    for (int i = 0; i < FLAP_SEEN_CHIPS; i++) {
        const flap_seen_t *v = &f->seen[pos][i];
        if (memcmp(v->chip, k->key[pos], FLAP_CHIP_LEN) || !blank_confirmed(f, pos, v)) continue;
        flap_calib_t *cal = calib_for(f, p);
        cal->out[pos][0] = v->code[0] ^ (uint8_t)(BLANK_WAY >> 8);
        cal->out[pos][1] = v->code[1] ^ (uint8_t)BLANK_WAY;
        cal->out_known |= (uint8_t)BIT_(pos);
        flog(f, "Directions of record %u read from the record without a chip", pos + 1u);
        return true;
    }
    return false;
}

// Sets the key of the chip bytes of a position, forgetting those of another session.
// Returns true if it has just changed.
static bool set_chip_key_as(flap_t *f, const uint8_t *hdr, unsigned pos, const uint8_t key[FLAP_CHIP_LEN],
                            bool sure)
{
    flap_chip_key_t *k = &f->st.chip_key;
    if (memcmp(k->hdr, hdr, 2)) {
        // the passages it can read keep their number, which the key of this session will not give
        for (int i = 0; i < FLAP_PASSAGES; i++) {
            flap_passage_t *p = &f->passages[i];
            if (p->id && !p->chip_read && flap_passage_number(f, p, p->chip)) p->chip_read = true;
        }
        k->known = 0;
        f->st.chip_key_sure = 0;
        memcpy(k->hdr, hdr, 2);
    } else if ((k->known & BIT_(pos)) && !memcmp(k->key[pos], key, FLAP_CHIP_LEN)) {
        if (sure && !(f->st.chip_key_sure & BIT_(pos))) {
            f->st.chip_key_sure |= (uint8_t)BIT_(pos);
            f->dirty = true;
        }
        return false;
    }
    memcpy(k->key[pos], key, FLAP_CHIP_LEN);
    k->known |= BIT_(pos);
    if (sure) f->st.chip_key_sure |= (uint8_t)BIT_(pos);
    else f->st.chip_key_sure &= (uint8_t)~BIT_(pos);
    f->dirty = true;
    flog(f, "Chip numbers of record %u can now be read", pos + 1u);
    return true;
}

static bool set_chip_key(flap_t *f, const uint8_t *hdr, unsigned pos, const uint8_t key[FLAP_CHIP_LEN])
{
    return set_chip_key_as(f, hdr, pos, key, false);
}

// Without a chip the flap sends an empty number, so those bytes are the key of the
// position. Where the command key cannot tell such a record, that value is recognised
// because it turns others into configured numbers. Returns true if the key of the position
// has just changed.
static bool learn_chip_key(flap_t *f, const uint8_t *hdr, unsigned pos)
{
    // the direction bytes tell the record without a chip for sure, where the frequencies
    // and the configured numbers cannot (one pet: both values as frequent, both explained)
    const flap_seen_t *sure = blank_by_direction(f, pos);
    if (sure) return set_chip_key_as(f, hdr, pos, sure->chip, true);
    const flap_chip_key_t *kk = &f->st.chip_key;
    if (!memcmp(kk->hdr, hdr, 2) && (kk->known & f->st.chip_key_sure & BIT_(pos))) return false;
    const flap_seen_t *best = NULL;
    int best_score = 0;
    for (int i = 0; i < FLAP_SEEN_CHIPS; i++) {
        const flap_seen_t *v = &f->seen[pos][i];
        // the direction bytes of a record without a chip never change: not that one
        int score = v->count && !v->code_varies ? key_score(f, pos, v->chip) : 0;
        if (!score) continue;
        // "no chip" follows the passages: on a tie it is the most frequent value, or the latest
        if (!best || score > best_score || (score == best_score &&
            (v->count > best->count || (v->count == best->count && v->last > best->last)))) {
            best = v;
            best_score = score;
        }
    }
    const flap_chip_key_t *k = &f->st.chip_key;
    bool known = !memcmp(k->hdr, hdr, 2) && (k->known & BIT_(pos));
    if (!best) {
        // no configured number appears: look for the value that makes the others look like chips
        if (known || !((best = discover_blank(f, pos)) || (best = blank_by_direction(f, pos)))) return false;
    } else if (known) {
        if (!memcmp(k->key[pos], best->chip, FLAP_CHIP_LEN)) return false;
        // a key is only replaced by one explaining more, or as much with a more frequent value
        int score = key_score(f, pos, k->key[pos]);
        unsigned count = 0;
        for (int i = 0; i < FLAP_SEEN_CHIPS; i++) {
            if (!memcmp(f->seen[pos][i].chip, k->key[pos], FLAP_CHIP_LEN)) count = f->seen[pos][i].count;
        }
        if (best_score < score || (best_score == score && best->count <= count)) return false;
    }
    return set_chip_key(f, hdr, pos, best->chip);
}

// The command key does not reach a second record. One which is the same after two different
// pets went through has no chip: it is a detection following the passage, so its chip bytes
// are the key of its position. With one pet its first records are all of the same chip: the
// second one, code included, being the same after it went out and after it came in tells as
// much. Its direction is the key of the directions of the position, as in learn_second_blank.
// Returns true if that key has just changed.
static bool learn_second_key(flap_t *f, const flap_passage_t *p, const uint8_t *first_chip, int first_way)
{
    if (first_way != REC_WENT_OUT && first_way != REC_CAME_IN) return false;
    bool same = !memcmp(f->pair.hdr, p->hdr, 2) && !memcmp(f->pair.second, p->chip, FLAP_CHIP_LEN);
    bool pets = same && memcmp(f->pair.first, first_chip, FLAP_CHIP_LEN);
    // (with several pets, it could be another one following each time)
    bool one_pet = f->cfg.numbered && !(f->cfg.numbered & (f->cfg.numbered - 1));
    bool ways = one_pet && same && f->pair.way >= 0 && f->pair.way != first_way && !memcmp(f->pair.code, p->code, 2);
    memcpy(f->pair.hdr, p->hdr, 2);
    memcpy(f->pair.first, first_chip, FLAP_CHIP_LEN);
    memcpy(f->pair.second, p->chip, FLAP_CHIP_LEN);
    memcpy(f->pair.code, p->code, 2);
    f->pair.way = first_way;
    if (!pets && !ways) return false;
    bool learnt = set_chip_key_as(f, p->hdr, p->pos, p->chip, ways);
    if (!ways) return learnt;
    flap_calib_t *cal = calib_for(f, p);
    if (!(cal->out_known & BIT_(p->pos))) {
        cal->out[p->pos][0] = p->code[0] ^ (uint8_t)(BLANK_WAY >> 8);
        cal->out[p->pos][1] = p->code[1] ^ (uint8_t)BLANK_WAY;
        cal->out_known |= (uint8_t)BIT_(p->pos);
        f->dirty = true;
        flog(f, "Directions of record %u read from the record without a chip", p->pos + 1u);
        learnt = true;
    }
    return learnt;
}

// Without the command key, the same: a second record which is the same after a first
// one read going out and after one read coming in (with one pet, the first records are
// all of the same chip) has no chip. Its direction bytes are then the key of the
// directions of its position, as for the first record (calibrate_from_blank).
static bool learn_second_blank(flap_t *f, const flap_passage_t *p, const uint8_t *b)
{
    const flap_calib_t *c = &f->st.calib;
    const flap_chip_key_t *k = &f->st.chip_key;
    if (!p->pos || memcmp(c->hdr, p->hdr, 2) || !(c->out_known & 1)) return false;
    if (!memcmp(k->hdr, p->hdr, 2) && (k->known & BIT_(p->pos))) return false;
    const uint8_t *r0 = b + LONG_HEADER;
    unsigned way0 = (unsigned)((r0[17] ^ c->out[0][0]) << 8 | (r0[18] ^ c->out[0][1]));
    if (way0 != REC_WENT_OUT && way0 != REC_CAME_IN) return false;
    bool blank = !memcmp(f->pair.hdr, p->hdr, 2) && !memcmp(f->pair.second, p->chip, FLAP_CHIP_LEN) &&
                 f->pair.way >= 0 && (unsigned)f->pair.way != way0;
    memcpy(f->pair.hdr, p->hdr, 2);
    memcpy(f->pair.second, p->chip, FLAP_CHIP_LEN);
    f->pair.way = (int32_t)way0;
    if (!blank || !set_chip_key_as(f, p->hdr, p->pos, p->chip, true)) return false;
    flap_calib_t *cal = calib_for(f, p);
    cal->out[p->pos][0] = p->code[0] ^ (uint8_t)(BLANK_WAY >> 8);
    cal->out[p->pos][1] = p->code[1] ^ (uint8_t)BLANK_WAY;
    cal->out_known |= (uint8_t)BIT_(p->pos);
    flog(f, "Directions of record %u read from the record without a chip", p->pos + 1u);
    return true;
}

int flap_new_chips(const flap_t *f, uint8_t out[][FLAP_CHIP_LEN], int max)
{
    const flap_chip_key_t *k = &f->st.chip_key;
    int count = 0;
    if (memcmp(k->hdr, f->seen_hdr, 2)) return 0;
    for (unsigned pos = 0; pos < FLAP_LONG_RECORDS; pos++) {
        if (!(k->known & BIT_(pos))) continue;
        for (int i = 0; i < FLAP_SEEN_CHIPS && count < max; i++) {
            const flap_seen_t *v = &f->seen[pos][i];
            if (!v->count) continue;
            uint8_t number[FLAP_CHIP_LEN];
            for (int j = 0; j < FLAP_CHIP_LEN; j++) number[j] = v->chip[j] ^ k->key[pos][j];
            if (is_blank(number) || slot_of_number(f, number)) continue;
            bool listed = false;
            for (int j = 0; j < count; j++) listed = listed || !memcmp(out[j], number, FLAP_CHIP_LEN);
            if (!listed) memcpy(out[count++], number, FLAP_CHIP_LEN);
        }
    }
    return count;
}

int flap_add_pet(flap_t *f, const uint8_t number[FLAP_CHIP_LEN], const char *name)
{
    if (is_blank(number) || !name[strspn(name, " ")]) return 0;
    int slot = slot_of_number(f, number);
    for (int i = 0; i < FLAP_MAX_PETS && !slot; i++) {
        if (!(f->cfg.numbered & BIT_(i)) && f->cfg.pets[i][0] && str_ieq(f->cfg.pets[i], name)) slot = i + 1;
    }
    for (int i = 0; i < FLAP_MAX_PETS && !slot; i++) {
        if (!(f->cfg.numbered & BIT_(i)) && !flap_pet_known(f, i + 1)) slot = i + 1;
    }
    if (!slot || !flap_rename_pet(f, slot, name)) return 0;
    set_number(f, slot, number);
    return slot;
}

// Moves the pet of a passage, once, if its chip and direction are known. A pet which did not
// go through stays where it was, and the event tells it.
static void apply_passage(flap_t *f, flap_passage_t *p, flap_time_t t)
{
    int slot = flap_passage_slot(f, p), dir = flap_passage_dir(f, p);
    if (p->applied || !is_pet(slot) || dir < 0) return;
    p->applied = true;
    // read with the command key or the calibration: nothing is inferred
    emit_pet(f, t, (flap_dir_t)dir, slot, "", true);
}

// The flap repeats a report until it is satisfied: a record counts once.
static bool passage_seen(const flap_t *f, const uint8_t *hdr, unsigned pos, const uint8_t *stamp)
{
    for (int i = 0; i < FLAP_PASSAGES; i++) {
        const flap_passage_t *p = &f->passages[i];
        if (p->id && p->pos == pos && !memcmp(p->hdr, hdr, 2) && !memcmp(p->stamp, stamp, sizeof p->stamp)) {
            return true;
        }
    }
    return false;
}

static void log_passage(flap_t *f, const flap_passage_t *p)
{
    int slot = flap_passage_slot(f, p), dir = flap_passage_dir(f, p);
    char who[12] = "no chip";
    if (slot != FLAP_NOT_A_PET) snprintf(who, sizeof who, "pet %d", slot);
    flog(f, "Passage %u (record %u): chip %02x%02x%02x%02x%02x%02x code %02x%02x, %s, %s",
         (unsigned)p->id, p->pos + 1u, p->chip[0], p->chip[1], p->chip[2], p->chip[3], p->chip[4], p->chip[5],
         p->code[0], p->code[1], who, dir < 0 ? "no direction" : flap_dir_name(dir));
}

// The passages made while the flap sends its memory follow the record of a place, and are not
// sent again: only the long key of the session, known when the hub assigned it, reaches them.
static void read_joined_passages(flap_t *f, const uint8_t *b, size_t n, flap_time_t t)
{
    rec_setting_t s;
    if (n <= REC_LIST_LEN || !is_list_length(n) || !rec_read_report(&f->st.records.key, b, n, &s)) return;
    const rec_deep_key_t *key = &f->deep.key;
    bool known = key->valid && !memcmp(key->hdr, b + 2, 2);
    for (size_t at = REC_LIST_LEN - 1, pos = FLAP_LONG_RECORDS; at + LONG_RECORD < n; at += LONG_RECORD, pos++) {
        uint8_t r[LONG_RECORD];
        if (!known || at + LONG_RECORD > key->reach) {
            flog(f, "A passage sent with place %u cannot be read", s.place);
            return;
        }
        for (size_t i = 0; i < LONG_RECORD; i++) r[i] = b[at + i] ^ key->k[at + i];
        if (r[0] != LONG_RECORD - 1 || r[1] != REC_PASSAGE || r[2]) continue;
        if (passage_seen(f, b + 2, (unsigned)pos, r + 3)) continue;
        flap_passage_t *p = &f->passages[f->passage_id % FLAP_PASSAGES];
        memset(p, 0, sizeof *p);
        p->id = ++f->passage_id;
        memcpy(p->hdr, b + 2, 2);
        p->pos = (uint8_t)pos;      // after those of a report of passages: their keys do not apply
        memcpy(p->stamp, r + 3, sizeof p->stamp);
        memcpy(p->code, r + 17, sizeof p->code);
        memcpy(p->chip, r + 19, FLAP_CHIP_LEN);
        format_time(p->time, t);
        p->chip_read = p->dir_read = true;
        p->dir = dir_of_way((unsigned)(r[17] << 8 | r[18]));
        log_passage(f, p);
        int slot = flap_passage_slot(f, p);
        if (slot == FLAP_NOT_A_PET) continue;
        publish(f, FLAP_PUB_PASSAGE, slot);
        apply_passage(f, p, t);
    }
}

static void handle_long_report(flap_t *f, const uint8_t *b, size_t n, flap_time_t t)
{
    size_t records = (n - LONG_HEADER - 1) / LONG_RECORD;
    // the command key reaches the direction of the first record only
    int first_way = rec_read_direction(&f->st.records.key, b, n);
    for (unsigned pos = 0; pos < records && pos < FLAP_LONG_RECORDS; pos++) {
        const uint8_t *r = b + LONG_HEADER + LONG_RECORD * pos;
        if (passage_seen(f, b + 2, pos, r + 3)) continue;
        flap_passage_t *p = &f->passages[f->passage_id % FLAP_PASSAGES];
        memset(p, 0, sizeof *p);
        p->id = ++f->passage_id;
        memcpy(p->hdr, b + 2, 2);
        p->pos = (uint8_t)pos;
        memcpy(p->stamp, r + 3, sizeof p->stamp);
        memcpy(p->code, r + 17, sizeof p->code);
        memcpy(p->chip, r + 19, FLAP_CHIP_LEN);
        format_time(p->time, t);
        int way = pos ? -1 : first_way;
        p->dir_read = way >= 0;
        p->dir = way < 0 ? -1 : dir_of_way((unsigned)way);
        note_chip(f, p);
        // With the command key, only what is read tells a record without a chip, as
        // comparing values may take a pet passing often for it
        bool learnt;
        if (first_way < 0) {
            learnt = learn_chip_key(f, p->hdr, pos);
            learnt = learn_second_blank(f, p, b) || learnt;
            learnt = calibrate_from_blank(f, p) || learnt;
        } else if (!pos) {
            learnt = (way & 0xff) == REC_NO_CHIP && set_chip_key(f, p->hdr, pos, p->chip);
        } else {
            learnt = learn_second_key(f, p, b + LONG_HEADER + 19, first_way);
        }
        if (learnt) {
            // the passages received just before the key was found, oldest first
            for (uint32_t age = FLAP_PASSAGES - 1; age > 0; age--) {
                if (p->id <= age) continue;
                flap_passage_t *q = &f->passages[(p->id - age - 1) % FLAP_PASSAGES];
                if (q->pos == pos && !memcmp(q->hdr, p->hdr, 2)) apply_passage(f, q, t);
            }
        }
        log_passage(f, p);
        int slot = flap_passage_slot(f, p);
        // a record without a chip follows most passages and tells nothing of the pets: it is
        // kept to recognise its repetitions, and only goes to the log
        if (slot == FLAP_NOT_A_PET) continue;
        publish(f, FLAP_PUB_PASSAGE, slot);
        apply_passage(f, p, t);
    }
}

// ---- frame decoding ----

static bool is_duplicate(flap_t *f, const uint8_t *p, size_t n, int64_t now_ms)
{
    uint32_t h = 2166136261u;   // FNV-1a
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    int slot = 0;
    for (int i = 0; i < FLAP_DEDUP_SLOTS; i++) {
        if (f->dedup[i].used && f->dedup[i].hash == h) {
            if (now_ms - f->dedup[i].ms < 5000) return true;
            slot = i;
            break;
        }
        // otherwise reuse a free entry, else the oldest one
        if (f->dedup[slot].used && (!f->dedup[i].used || f->dedup[i].ms < f->dedup[slot].ms)) slot = i;
    }
    f->dedup[slot].used = true;
    f->dedup[slot].hash = h;
    f->dedup[slot].ms = now_ms;
    return false;
}

// True if the report gives the battery of a flap using records.
static bool hear_battery(flap_t *f, const uint8_t *b, size_t n, flap_time_t t, int64_t now_ms)
{
    uint16_t millivolts;
    if (!rec_read_battery(&f->st.records.key, b, n, &millivolts)) return false;
    if (is_duplicate(f, b + 4, n - 4, now_ms)) return true;
    f->st.battery.valid = true;
    f->st.battery.adc = 0;     // told by the next check-in
    f->st.battery_mv = millivolts;
    f->checkin.mv_ms = now_ms;
    f->st.battery.clock[0] = '\0';
    format_time(f->st.battery.time, t);
    f->dirty = true;
    flog(f, "BATTERY %.2fV (%d%%)", flap_battery_volts(f), flap_battery_pct(f));
    publish(f, FLAP_PUB_BATTERY, 0);
    return true;
}

// ---- the command key of a flap using records, from its own reports (keysearch) ----
// Every byte of a report from byte 4 on is XORed with the keystream of the session, the same at a
// given offset in the commands, so the bytes whose value in the clear is known give the key. A
// session number always has the same keystream: a flap going back to a session it used before
// (after a battery change, say) has the key it had then, so the keys learnt are kept by session
// (st.learnt) and used again once a report of the session checks against them.
//
// Learnt without sending anything:
//   4       the length (n - 2), in every report
//   6..8    a status report (57 bytes): its record length 0x18, type 0x0c, a zero; or a passage:
//           length 0x1e, type 0x13, a zero
//   10      a status or a passage: the high byte of its number, 0 (checked by step 2's answer)
//   11..14  the record time: the clock of the flap, read from the check-ins (minute in the clear,
//           seconds from when it changes), with the real date if it is the real time, else the
//           date of a clock the flap restarted (all zero): the keys the delays of 0 to 12 s
//           give, kept while each new record gives them too
//   15..18  a passage: zeros; 17, 18 also a status (its battery has 4 bytes, the top 2 zero)
//   21, 22  a status: zeros; 22 also a passage, if the one before was less than 4 h 40 earlier
//           (19..22 are the milliseconds since the flap was last used)
//   23, 24  a passage of a pet going out (the calibration: direction 00 00)
//   25..31  a status: zeros, 31 0x18; or the record without a chip: chip and type zero
// Then (step 2) memory requests, their checksum XORed with 0..255 in turn: a wrong key byte at
// 9..13 only changes the number, the time and the checksum the flap checks, so one of the 256 is
// right. The flap acknowledges it with the number it read, which gives 9 and 10, and so the XOR
// of the errors at 11..13 (tfold), which every command then folds into its checksum. Its answer
// lists the memory, one record at a time once the previous one is acknowledged (the flap does
// not check the number of an acknowledgement); the records give 19, 20 (an empty place: target
// 00 x6 07) and 23, 24 (the place, counted from 1, and the end, 0). Once 4 and 6..24 are known,
// the key is installed as the command key, with the fold in byte 13, and the clock of the flap
// is set: its minute in the check-ins then tells the error of byte 11, which is fixed and the
// clock set again. Requests, acknowledgements and the clock change no setting of the flap.

enum { KS_WAIT, KS_SEARCH, KS_REQUEST, KS_LIST, KS_CLOCK, KS_DONE };

#define KS_TRIES        1024    // the 256 checksums, four rounds: each request is sent once, some get lost
#define KS_SPACING      2       // check-ins between commands, for the flap to talk
#define KS_ANSWER       24      // check-ins left to the flap to answer a request it took
#define KS_NEED_SEARCH  (1u << 4 | 0x7u << 6 | 1u << 10 | 0x7u << 15)
#define KS_COMMAND      (1u << 4 | 0x7ffffu << 6)

static void ks_set(flap_t *f, unsigned i, uint8_t v)
{
    f->ks.k[i] = v;
    f->ks.known |= 1u << i;
    f->ks.maybe &= ~(1u << i);
}

// Not known, or only from an assumption.
static bool ks_open(const flap_t *f, unsigned i)
{
    return !((f->ks.known >> i) & 1) || ((f->ks.maybe >> i) & 1);
}

// An assumption: replaces an earlier one, never a byte heard in the clear.
static void ks_guess(flap_t *f, unsigned i, uint8_t v)
{
    if ((f->ks.known >> i) & 1 && !((f->ks.maybe >> i) & 1)) return;
    ks_set(f, i, v);
    f->ks.maybe |= 1u << i;
}

static bool ks_has(const flap_t *f, unsigned i)
{
    return (f->ks.known >> i) & 1;
}

static void ks_hex(const uint8_t *b, size_t n, char *out, size_t size)
{
    size_t m = 0;
    out[0] = '\0';
    for (size_t i = 0; i < n && m + 3 <= size; i++) m += (size_t)snprintf(out + m, size - m, "%02x", b[i]);
}

// Which bytes are known, never their value: the log is read without a password (debug_log.h).
static void ks_log_key(flap_t *f)
{
    char line[sizeof f->ks.shown];
    size_t len = (size_t)snprintf(line, sizeof line, "KEYSEARCH %02x%02x t%u k4..31", f->ks.hdr[0], f->ks.hdr[1],
                                  f->ks.tkeys);
    for (unsigned i = 4; i < 32 && len + 3 < sizeof line; i++) {
        if (i == 5) continue;
        len += (size_t)snprintf(line + len, sizeof line - len, "%s", ks_has(f, i) ? " ok" : " ??");
    }
    if (strcmp(line, f->ks.shown)) {
        snprintf(f->ks.shown, sizeof f->ks.shown, "%s", line);
        flog(f, "%s", line);
    }
}

// ---- the clock of the flap ----

// The time of day of the flap at `utc` in seconds, -1 while its seconds are not known.
static int32_t ks_flap_tod(const flap_t *f, int64_t utc)
{
    if (f->ks.edge_min < 0) return -1;
    int64_t s = (int64_t)f->ks.edge_min * 60 + (utc - f->ks.edge_utc);
    return (int32_t)(((s % 86400) + 86400) % 86400);
}

// True if the clock of the flap shows the real time (UTC, within 2 minutes).
static bool ks_flap_real(const flap_t *f, int64_t utc)
{
    int32_t tod = ks_flap_tod(f, utc);
    if (tod < 0) return false;
    int32_t d = tod - (int32_t)(((utc % 86400) + 86400) % 86400);
    if (d < 0) d = -d;
    return d < 120 || d > 86400 - 120;
}

// The record time the flap writes at `utc`, packed as in its records.
static void ks_pack_flap(const flap_t *f, int64_t utc, uint8_t out[4])
{
    if (ks_flap_real(f, utc)) {
        rec_pack_time(utc, out);
        return;
    }
    // a clock the flap restarted: its date stays zero
    int32_t tod = ks_flap_tod(f, utc);
    uint32_t v = (uint32_t)(tod / 3600) << 12 | (uint32_t)(tod / 60 % 60) << 6 | (uint32_t)(tod % 60);
    for (unsigned i = 0; i < 4; i++) out[i] = (uint8_t)(v >> (8 * i));
}

// A check-in: the minute of the flap's clock, in the clear (bytes 4, 5).
static void ks_clock(flap_t *f, const uint8_t *b, size_t n, int64_t utc)
{
    if (n < 6 || b[4] >= 24 || b[5] >= 60) return;
    int16_t min = (int16_t)(b[4] * 60 + b[5]);
    // the minute changed since the check-in before, 5 s earlier: it began in between
    if (f->ks.ci_min >= 0 && min == (f->ks.ci_min + 1) % 1440 && utc - f->ks.ci_utc <= 15) {
        f->ks.edge_min = min;
        f->ks.edge_utc = (f->ks.ci_utc + utc + 1) / 2;
    } else if (f->ks.edge_min >= 0 && ks_flap_tod(f, utc) / 60 != min &&
               ks_flap_tod(f, utc + 5) / 60 != min && ks_flap_tod(f, utc - 5) / 60 != min) {
        f->ks.edge_min = -1;    // the clock was set: wait for its next minute
        f->ks.tkeys = 0;
    }
    f->ks.ci_min = min;
    f->ks.ci_utc = utc;
}

// ---- the keys learnt, by session ----

static rec_key_t *ks_learnt(flap_t *f, const uint8_t hdr[2])
{
    for (unsigned i = 0; i < FLAP_LEARNT_KEYS; i++) {
        rec_key_t *k = &f->st.learnt[i];
        if (k->valid && !memcmp(k->hdr, hdr, 2)) return k;
    }
    return NULL;
}

static void ks_remember(flap_t *f, const rec_key_t *key)
{
    rec_key_t *slot = ks_learnt(f, key->hdr);
    for (unsigned i = 0; !slot && i < FLAP_LEARNT_KEYS; i++) {
        if (!f->st.learnt[i].valid) slot = &f->st.learnt[i];
    }
    if (!slot) {    // full: the oldest goes
        memmove(&f->st.learnt[0], &f->st.learnt[1], sizeof f->st.learnt[0] * (FLAP_LEARNT_KEYS - 1));
        slot = &f->st.learnt[FLAP_LEARNT_KEYS - 1];
    }
    *slot = *key;
    f->dirty = true;
}

// Forgets the key of another session, and takes the one learnt before for this one, if any.
static void ks_seed(flap_t *f, const uint8_t *hdr)
{
    int16_t ci_min = f->ks.ci_min, edge_min = f->ks.edge_min;
    int64_t ci_utc = f->ks.ci_utc, edge_utc = f->ks.edge_utc;
    memset(&f->ks, 0, sizeof f->ks);
    f->ks.ci_min = ci_min;
    f->ks.ci_utc = ci_utc;
    f->ks.edge_min = edge_min;
    f->ks.edge_utc = edge_utc;
    memcpy(f->ks.hdr, hdr, 2);
    // the command key installed before the keys were kept by session
    rec_key_t *current = &f->st.records.key;
    if (current->valid && !ks_learnt(f, current->hdr)) ks_remember(f, current);
    const rec_key_t *k = ks_learnt(f, hdr);
    if (!k) return;
    for (unsigned i = 4; i < REC_KEY_LEN; i++) {
        if (i != 5) ks_set(f, i, k->k[i]);
    }
    f->ks.raw5 = k->raw5;
    f->ks.maybe = KS_COMMAND;   // until a report checks against it
    f->ks.verify = true;
    flog(f, "KEYSEARCH session %02x%02x: key learnt before, checked against its next report", hdr[0], hdr[1]);
}

// ---- reports ----

static void ks_answer(flap_t *f, const uint8_t *b, size_t n);
static void ks_install(flap_t *f);

// A key byte heard in the clear, `v`: a byte taken before from an assumption must agree.
static bool ks_check(flap_t *f, unsigned i, uint8_t v)
{
    if (!ks_has(f, i)) {
        ks_set(f, i, v);
        return true;
    }
    if (f->ks.k[i] == v || ((f->ks.maybe >> i) & 1 && !f->ks.verify)) {
        f->ks.k[i] = v;         // heard in the clear: replaces an assumption
        f->ks.maybe &= ~(1u << i);
        return true;
    }
    return false;
}

// The key learnt before for this session does not decode its reports: learnt again.
static void ks_forget(flap_t *f, const char *why)
{
    rec_key_t *k = ks_learnt(f, f->ks.hdr);
    if (k) {
        memset(k, 0, sizeof *k);
        f->dirty = true;
    }
    rec_key_t *current = &f->st.records.key;
    if (current->valid && !memcmp(current->hdr, f->ks.hdr, 2)) {
        memset(current, 0, sizeof *current);
        f->dirty = true;
    }
    uint8_t hdr[2] = { f->ks.hdr[0], f->ks.hdr[1] };
    ks_seed(f, hdr);
    flog(f, "KEYSEARCH key of session %02x%02x forgotten (%s): learning it again", hdr[0], hdr[1], why);
}

// A report the key does not decode: the key is kept until three in a row, as one odd report must
// not cost a good key. Returns true if it is forgotten.
static bool ks_strike(flap_t *f, const char *why)
{
    if (++f->ks.strikes < 3) {
        flog(f, "KEYSEARCH %s (%u of 3): the key is kept", why, f->ks.strikes);
        return false;
    }
    ks_forget(f, why);
    return true;
}

static bool ks_long(size_t n)
{
    return n >= LONG_HEADER + LONG_RECORD + 1 && (n - LONG_HEADER - 1) % LONG_RECORD == 0;
}

// True if a status was made in the first 10 minutes after new batteries: the clock of the flap
// restarts from zero, without a date.
static bool ks_restarted(const flap_t *f, const uint8_t *b)
{
    uint32_t v = 0;
    for (unsigned i = 0; i < 4; i++) {
        if (!ks_has(f, 11 + i)) return false;
        v |= (uint32_t)(b[11 + i] ^ f->ks.k[11 + i]) << (8 * i);
    }
    return v < 10u << 6;        // seconds in bits 0..5, minutes above
}

static void ks_report(flap_t *f, const uint8_t *b, size_t n, flap_time_t t)
{
    if (n < 19 || n > 127 || b[0] != 0x01) return;
    if (memcmp(f->ks.hdr, b + 2, 2)) ks_seed(f, b + 2);
    bool relearnt = f->ks.verify;
    f->ks.raw5 = b[5];
    if (!ks_check(f, 4, b[4] ^ (uint8_t)(n - 2))) {
        if (ks_learnt(f, f->ks.hdr) && !ks_strike(f, "byte 4")) return;
        ks_set(f, 4, b[4] ^ (uint8_t)(n - 2));
        relearnt = false;
    }
    bool status = n == 57 && (!ks_has(f, 7) || (b[7] ^ f->ks.k[7]) == 0x0c);
    bool passage = ks_long(n) && (!ks_has(f, 7) || (b[7] ^ f->ks.k[7]) == 0x13);
    bool ok = true;
    if (status) {
        ok = ks_check(f, 6, b[6] ^ 0x18) && ks_check(f, 7, b[7] ^ 0x0c) && ks_check(f, 8, b[8]) &&
             ks_check(f, 17, b[17]) && ks_check(f, 18, b[18]) && ks_check(f, 21, b[21]) && ks_check(f, 22, b[22]);
        for (unsigned i = 25; ok && i < 31; i++) ok = ks_check(f, i, b[i]);
        if (ok) ok = ks_check(f, 31, b[31] ^ 0x18);
        ks_guess(f, 10, b[10]);
    } else if (passage) {
        ok = ks_check(f, 6, b[6] ^ 0x1e) && ks_check(f, 7, b[7] ^ 0x13) && ks_check(f, 8, b[8]);
        for (unsigned i = 15; ok && i < 19; i++) ok = ks_check(f, i, b[i]);
        // 19..22: milliseconds since the flap was last used, so 22 is 0 up to 4 h 40 only
        if (!f->ks.verify) ks_guess(f, 22, b[22]);
        ks_guess(f, 10, b[10]);
        // the direction of a pet going out, and the record without a chip, as the flap code found
        // them: 23, 24 and 25..31 (taken as assumptions: the flap code may still correct them)
        const flap_chip_key_t *k = &f->st.chip_key;
        const flap_calib_t *c = &f->st.calib;
        if (ok && !memcmp(c->hdr, b + 2, 2) && (c->out_known & 1)) {
            ks_guess(f, 23, c->out[0][0]);
            ks_guess(f, 24, c->out[0][1]);
        }
        if (ok && !memcmp(k->hdr, b + 2, 2) && (k->known & 1)) {
            for (unsigned i = 0; i < FLAP_CHIP_LEN; i++) ks_guess(f, 25 + i, k->key[0][i]);
        }
    }
    if (!ok) {
        if (relearnt || ks_learnt(f, f->ks.hdr)) ks_strike(f, "a report does not decode");
        return;
    }
    if (status || passage) f->ks.strikes = 0;
    f->ks.saw_status |= status;
    f->ks.saw_passage |= passage;
    if (relearnt && (status || passage)) {
        // the key learnt before decodes this report: the command key again
        f->ks.maybe = 0;
        f->ks.verify = false;
        f->ks.tkeys = 1;
        f->ks.tkey[0] = (uint32_t)f->ks.k[11] | (uint32_t)f->ks.k[12] << 8 | (uint32_t)f->ks.k[13] << 16 |
                        (uint32_t)f->ks.k[14] << 24;
        flog(f, "KEYSEARCH session %02x%02x: the key learnt before checks", b[2], b[3]);
        ks_install(f);
        // its clock restarted with the batteries: set it
        f->ks.state = KS_CLOCK;
        f->ks.clock_tries = 0;
        f->ks.clock_utc = 0;
        return;
    }
    if (status && f->ks.state == KS_DONE && ks_restarted(f, b)) {
        flog(f, "KEYSEARCH the clock of the flap restarted: set again");
        f->ks.state = KS_CLOCK;
        f->ks.clock_tries = 0;
        f->ks.clock_utc = 0;
    }
    // the record time, in the first record of a status or a passage
    if (t.valid && (status || passage) && f->ks.state == KS_WAIT && ks_flap_tod(f, t.utc) >= 0) {
        uint32_t mine[13];
        for (unsigned d = 0; d < 13; d++) {
            uint8_t tp[4];
            ks_pack_flap(f, t.utc - d, tp);
            mine[d] = (uint32_t)(b[11] ^ tp[0]) | (uint32_t)(b[12] ^ tp[1]) << 8 |
                      (uint32_t)(b[13] ^ tp[2]) << 16 | (uint32_t)(b[14] ^ tp[3]) << 24;
        }
        unsigned kept = 0;
        for (unsigned i = 0; i < f->ks.tkeys; i++) {
            for (unsigned d = 0; d < 13; d++) {
                if (f->ks.tkey[i] == mine[d]) {
                    f->ks.tkey[kept++] = mine[d];
                    break;
                }
            }
        }
        if (!kept) {    // first record, or heard late (a retransmission): start again
            memcpy(f->ks.tkey, mine, sizeof mine);
            kept = 13;
        }
        f->ks.tkeys = (uint8_t)kept;
        for (unsigned i = 0; i < 4; i++) ks_guess(f, 11 + i, (uint8_t)(f->ks.tkey[0] >> (8 * i)));
        for (unsigned i = 0; i < 4; i++) f->ks.k[11 + i] = (uint8_t)(f->ks.tkey[0] >> (8 * i));
    }
    ks_log_key(f);
    if (!status && !passage) ks_answer(f, b, n);
}

// The key as far as it is known, for a command: unknown bytes 0.
static rec_key_t ks_key(const flap_t *f)
{
    rec_key_t key = { .valid = 1, .raw5 = f->ks.raw5 };
    memcpy(key.hdr, f->ks.hdr, 2);
    for (unsigned i = 4; i < REC_KEY_LEN; i++) key.k[i] = ks_has(f, i) ? f->ks.k[i] : 0;
    return key;
}

// Sends a request or an acknowledgement (18 bytes: the time at 10..13, the checksum at 17)
// built with ks_key, the errors of the key folded into its checksum.
static bool ks_send(flap_t *f, uint8_t *frame, size_t n, uint8_t fold, const char *what)
{
    frame[n - 1] ^= fold;
    if (!f->ops.send_record || !f->ops.send_record(f->ops.ctx, frame, n, true, false)) return false;
    char hex[2 * 32 + 1];
    ks_hex(frame, n, hex, sizeof hex);
    flog(f, "KEYSEARCH %s queued: %s", what, hex);
    f->ks.wait = KS_SPACING;
    return true;
}

// Installs the key as the command key of the session, and keeps it.
static void ks_install(flap_t *f)
{
    rec_key_t *current = &f->st.records.key;
    rec_key_t key = ks_key(f);
    key.number = 0x0400;
    if (current->valid && !memcmp(current->hdr, key.hdr, 2) && current->number > key.number) {
        key.number = current->number;
    }
    bool same = current->valid && !memcmp(current->hdr, key.hdr, 2) && !memcmp(current->k, key.k, sizeof key.k);
    *current = key;
    ks_remember(f, &key);
    f->dirty = true;
    if (!same) {
        flog(f, "KEYSEARCH command key installed: Command key learnt for session %02x%02x", key.hdr[0], key.hdr[1]);
        publish(f, FLAP_PUB_ALL, 0);
    }
}

// ---- check-ins: the steps that send ----

static void ks_checkin(flap_t *f, const uint8_t *b, size_t n, flap_time_t t, int64_t now_ms)
{
    if (!t.valid) return;
    ks_clock(f, b, n, t.utc);
    static const uint8_t none[2] = { 0, 0 };
    if (!memcmp(f->ks.hdr, none, 2) || f->ks.state == KS_DONE || assign_holds(f)) return;
    if (f->ks.wait) {
        f->ks.wait--;
        return;
    }
    uint8_t frame[REC_REQUEST_LEN];
    switch (f->ks.state) {
    case KS_WAIT: {
        if (f->ks.verify) return;       // a report must check against the key learnt before
        // a command key that works for this session: nothing to learn
        if (flap_command_key_ready(f) && !memcmp(f->st.records.key.hdr, f->ks.hdr, 2)) {
            f->ks.state = KS_DONE;
            return;
        }
        // the time key need not be exact: its errors at 11..13 are in the checksum the search
        // tries; byte 14 (the year) is the same for every candidate
        if ((f->ks.known & KS_NEED_SEARCH) != KS_NEED_SEARCH || !f->ks.tkeys) return;
        if (!f->ks.first_ms) {
            f->ks.first_ms = now_ms;
            flog(f, "KEYSEARCH session %02x%02x: memory requests start in a minute (clock of the flap %s)",
                 f->ks.hdr[0], f->ks.hdr[1], ks_flap_real(f, t.utc) ? "real" : "restarted");
        }
        if (now_ms - f->ks.first_ms < 60000) return;
        f->ks.state = KS_SEARCH;
        f->ks.tries = 0;
        break;
    }
    case KS_SEARCH: {
        if (f->ks.taken) {      // acknowledged, but no answer came: the same one again
            f->ks.taken = false;
            if (++f->ks.retaken <= 3) f->ks.tries--;
        }
        if (f->ks.tries >= KS_TRIES) {
            f->ks.state = KS_DONE;
            flog(f, "KEYSEARCH no answer to %u memory requests: stopped", KS_TRIES);
            return;
        }
        // key byte 9 unknown: taken as 0, the error only changes the number's high byte
        rec_key_t key = ks_key(f);
        if (!(f->ks.known >> 9 & 1)) key.k[9] = 0;
        uint8_t x = (uint8_t)f->ks.tries;
        rec_build_list_request(&key, (uint16_t)(0x0200 + x), t.utc, frame);
        frame[sizeof frame - 1] ^= x;
        // sent at one check-in, the next left free: a flap given a command at every check-in
        // cannot send its reports, nor the answer
        if (!(f->ops.send_probe ? f->ops.send_probe(f->ops.ctx, frame, sizeof frame)
              : f->ops.send_record && f->ops.send_record(f->ops.ctx, frame, sizeof frame, true, false))) return;
        f->ks.k10_sent = f->ks.k[10];
        f->ks.wait = KS_SPACING - 1;
        if (x % 32 == 0) flog(f, "KEYSEARCH memory request %u/%u queued", f->ks.tries + 1u, KS_TRIES);
        f->ks.tries++;
        return;
    }
    case KS_REQUEST: {
        f->ks.taken = false;
        if (f->ks.tries >= 3) {
            f->ks.state = KS_DONE;
            flog(f, "KEYSEARCH no answer to the memory request: stopped");
            return;
        }
        rec_key_t key = ks_key(f);
        rec_build_list_request(&key, (uint16_t)(0x0300 + f->ks.tries), t.utc, frame);
        if (ks_send(f, frame, sizeof frame, f->ks.tfold, "memory request")) f->ks.tries++;
        return;
    }
    case KS_LIST: {
        if (f->ks.ack_due) {
            rec_key_t key = ks_key(f);
            rec_build_ack_of(&key, f->ks.ack_number, t.utc, 0x11, frame);
            if (ks_send(f, frame, sizeof frame, f->ks.tfold, "acknowledgement of a memory record")) {
                f->ks.ack_due = false;
                f->ks.idle = 0;
            }
            return;
        }
        // the memory read is over once the flap sends no more records
        if (++f->ks.idle < 4) return;
        if ((f->ks.known & KS_COMMAND) != KS_COMMAND) {
            if (f->ks.tries < 3) {
                flog(f, "KEYSEARCH memory read stopped early: asking again");
                f->ks.state = KS_REQUEST;
                return;
            }
            f->ks.state = KS_DONE;
            flog(f, "KEYSEARCH memory read over, key incomplete: stopped");
            return;
        }
        // the errors of 11..13 folded into 13: the checksum of every command is right
        f->ks.k[13] ^= f->ks.tfold;
        f->ks.tfold = 0;
        ks_install(f);
        f->ks.state = KS_CLOCK;
        f->ks.clock_tries = 0;
        f->ks.clock_utc = 0;
        return;
    }
    case KS_CLOCK: {
        // the clock set with the key: its minute tells the error of key byte 11 (minute bits 2..5,
        // hour bits 0..3) and of byte 12's bit 0 (hour bit 4); the date stays as the errors left it
        if (!f->ks.clock_utc) {
            if (f->ks.clock_tries >= 5) {
                f->ks.state = KS_DONE;
                flog(f, "KEYSEARCH the clock of the flap could not be set right: done without it");
                return;
            }
            // not during a reading of the chips either, which the command would interrupt
            if (!f->utc || f->time_set.pending || f->pending_target >= 0 || f->pending_pet ||
                f->curfew_write.pending || f->list.step) {
                return;
            }
            flap_set_time(f, now_ms, 0);
            if (!f->time_set.pending) return;
            f->ks.clock_utc = t.utc;
            f->ks.clock_tries++;
            f->ks.wait = 3;
            return;
        }
        if (f->time_set.pending || n < 6 || b[4] >= 24 || b[5] >= 60) return;
        if (strncmp(f->time_set.status, "acknowledged", 12)) {
            flog(f, "KEYSEARCH the time command was not acknowledged: sent again");
            f->ks.clock_utc = 0;
            return;
        }
        int64_t at = f->ks.clock_utc;
        int32_t real = (int32_t)(((t.utc % 86400) + 86400) % 86400) / 60;
        int32_t shown = b[4] * 60 + b[5];
        int32_t d = ((shown - real) % 1440 + 1440) % 1440;
        // the command left at the next check-in, 5 s after it was built: a minute less is right
        if (!d || d == 1439) {
            f->ks.state = KS_DONE;
            flog(f, "KEYSEARCH the clock of the flap is right: done");
            return;
        }
        // which error of bytes 11, 12 makes the time sent (or a minute more, by now) read as shown?
        // One giving a minute of 60..63 reads as the hour after: the first error with a minute
        // below 60 is taken, and at the next attempt the first one above
        uint8_t sent[4], e11 = 0, e12 = 0;
        bool found = false;
        rec_pack_time(at, sent);
        for (unsigned way = 0; way < 2 && !found; way++) {
            bool over = (way + f->ks.clock_tries) % 2 == 0;
            for (unsigned e = 1; e < 512 && !found; e++) {
                uint32_t v = ((uint32_t)sent[0] | (uint32_t)sent[1] << 8 | (uint32_t)(sent[2] & 1) << 16) ^ e << 8;
                int32_t minute = (v >> 6) & 63, was = (int32_t)(v >> 12) * 60 + minute;
                if ((minute >= 60) != over) continue;
                int32_t gone = ((shown - was) % 1440 + 1440) % 1440;
                if (gone > 1) continue;
                e11 = (uint8_t)e;
                e12 = (uint8_t)(e >> 8);
                found = true;
            }
        }
        if (!found) return;
        rec_key_t *key = &f->st.records.key;
        key->k[11] ^= e11;
        key->k[12] ^= e12;
        key->k[13] ^= e11 ^ e12;    // the checksum unchanged
        f->ks.k[11] = key->k[11];
        f->ks.k[12] = key->k[12];
        f->ks.k[13] = key->k[13];
        ks_remember(f, key);
        flog(f, "KEYSEARCH the clock of the flap shows %02d:%02d: key bytes 11, 12 corrected, set again", b[4], b[5]);
        f->ks.clock_utc = 0;
        return;
    }
    default:
        return;
    }
}

bool flap_refuses_commands(const flap_t *f)
{
    return f->refuses;
}

bool flap_forget_key(flap_t *f)
{
    static const uint8_t none[2] = { 0, 0 };
    rec_key_t *key = &f->st.records.key;
    if (!key->valid) return false;
    // nothing more can be sent or confirmed
    if (f->pending_pet) fail_pet(f, "the key is searched again");
    if (f->pending_target >= 0) fail_cmd(f, "the key is searched again", -1);
    memset(&f->waiting, 0, sizeof f->waiting);
    f->time_set.pending = false;
    f->time_set.status[0] = 0;
    f->list.step = 0;
    f->list.wanted = f->list.ack_due = false;
    f->list.status[0] = 0;
    f->refuses = false;
    // no report since the start of the hub: the session of the key kept
    if (!memcmp(f->ks.hdr, none, 2)) memcpy(f->ks.hdr, key->hdr, 2);
    ks_forget(f, "asked by the user");
    memset(key, 0, sizeof *key);        // that of another session goes too
    f->assign.failed = 0;               // the hub may assign one at once, whatever came before
    f->assign.auto_ms = 0;
    publish(f, FLAP_PUB_ALL, 0);
    return true;
}

void flap_background_acked(flap_t *f)
{
    f->refuses = false;
    // the flap acknowledged the key frame: now wait for a report that decodes with the new key
    if (f->assign.phase == FLAP_ASSIGN_SEND) {
        f->assign.phase = FLAP_ASSIGN_VERIFY;
        f->assign.acked = true;
        f->assign.deadline_ms = 0;      // flap_tick sets the verify deadline
        snprintf(f->assign.status, sizeof f->assign.status,
                 "Schlüssel gesendet und quittiert, warte auf Bestätigung durch einen Report");
        flog(f, "ASSIGN key frame acknowledged: waiting for a report to confirm it");
        return;
    }
    f->list.taken = true;
    if (f->ks.state != KS_SEARCH && f->ks.state != KS_REQUEST) return;
    f->ks.taken = true;
    f->ks.wait = KS_ANSWER;
    flog(f, "KEYSEARCH the flap took the last memory request: waiting for its answer");
}

// ---- assigning a command key (flap_assign_key) ----

// Sends the key frame for the key being assigned. False if the radio could not take it.
static bool assign_send(flap_t *f)
{
    if (!f->ops.send_probe) return false;
    uint8_t frame[SN_KEY_FRAME_LEN];
    sn_build_key_frame(f->assign.master, frame);
    return f->ops.send_probe(f->ops.ctx, frame, sizeof frame);
}

// Sets the session of an assigned key up as verified and proven outright. We dictated the key, so
// the whole keystream -- including the clock bytes k[11]/k[12] -- is known for certain; the
// even/odd-hour clock dance the keysearch needs (it learns k[11] together with the flap's hour and
// must see two hours to tell the offset apart) is not needed here. Installing the radio key this
// way (flap_sync_key) unblocks the register-based clock sync and the lock commands, which a freshly
// searched, not-yet-verified session cannot do. A later report whose time does not line up is then
// read as the flap's own clock being wrong (observe_clock_key's session_proven branch sets
// clock.flap_wrong), never as the key being wrong -- which we know it is not, so it is never revoked.
static void assign_prove_session(flap_t *f, const rec_key_t *key)
{
    uint8_t ks[REC_KEY_LEN];
    sn_keystream(ks, REC_KEY_LEN, f->assign.master);
    int idx = find_session(f, key->hdr);
    flap_session_t *s = &f->st.sessions[idx];
    for (int i = 4; i < REC_KEY_LEN; i++) set_k(s, i, ks[i - 2]);
    uint8_t chk = 0x2C;                 // a 12-byte report has XOR(plain[4..11]) == 0x2C (solve_k10)
    for (int i = 4; i <= 11; i++) chk ^= s->k[i];
    s->chk12 = chk;
    s->has_chk12 = true;
    s->hours = 0xFFFFFFu;               // proven outright: k[11] is certain, not inferred from hours
    s->verified = true;
    f->st.active = (int8_t)idx;
    f->dirty = true;
    flap_sync_key(f);                   // push the key to the radio now that the session is verified
}

// Installs a key confirmed against a report as the command key of the session, exactly as the
// keysearch does on success, and ends the assignment. Because the hub dictated the key it also
// installs the deep key from the same master (so the longer records -- a report's curfew entries --
// decode at once) and marks the session verified and proven, which a searched key only becomes
// over time; a re-key is then immediately as capable as a session matured through normal use.
static void assign_install(flap_t *f, const rec_key_t *key, int64_t now_ms)
{
    f->st.records.key = *key;
    ks_remember(f, key);
    f->ks.state = KS_DONE;              // nothing left to search for this session
    rec_deep_key_from_master(&f->deep.key, f->assign.master, key->hdr, key->raw5);
    f->deep.type = 0;                   // not decoded from a captured command
    snprintf(f->deep.status, sizeof f->deep.status, "aus dem vergebenen Schlüssel abgeleitet");
    // keep the master so the deep key can be rebuilt after a restart (it is never saved itself)
    memcpy(f->st.deep_master, f->assign.master, 16);
    memcpy(f->st.deep_master_hdr, key->hdr, 2);
    f->st.deep_master_raw5 = key->raw5;
    f->st.deep_master_valid = true;
    assign_prove_session(f, key);
    f->dirty = true;
    f->assign.phase = FLAP_ASSIGN_IDLE;
    f->assign.deadline_ms = 0;
    f->assign.failed = 0;
    f->assign.auto_ms = now_ms + FLAP_ASSIGN_AUTO_RETRY_MS;
    // a flap just paired: its chips could not be read when it connected
    bool chips = false;
    for (int i = 0; i < FLAP_MAX_PETS; i++) chips |= f->st.records.chips[i].access != 0;
    if (!chips) flap_connected(f, now_ms);
    snprintf(f->assign.status, sizeof f->assign.status,
             "erfolgreich: Schlüssel für Sitzung %02x%02x vergeben und bestätigt",
             key->hdr[0], key->hdr[1]);
    flog(f, "ASSIGN command key installed for session %02x%02x", key->hdr[0], key->hdr[1]);
    publish(f, FLAP_PUB_ALL, 0);
}

// A report arrived while an assignment is under way: if it decodes with the assigned key, install
// it. The candidate key takes its session header and byte 5 from the report itself, so it works
// whichever session the flap opened after taking the key.
static void assign_on_report(flap_t *f, const uint8_t *b, size_t n, int64_t now_ms)
{
    if (f->assign.phase != FLAP_ASSIGN_SEND && f->assign.phase != FLAP_ASSIGN_VERIFY) return;
    if (n < 8 || b[0] != 0x01) return;
    rec_key_t key;
    rec_key_from_master(&key, f->assign.master, &b[2], b[5]);
    if (rec_key_fits(&key, b, n)) assign_install(f, &key, now_ms);
    else if (f->assign.phase == FLAP_ASSIGN_VERIFY) f->assign.heard = true;
}

// Drives the assignment's timeouts and resends; called from flap_tick.
static void assign_tick(flap_t *f, int64_t now_ms)
{
    switch (f->assign.phase) {
    case FLAP_ASSIGN_SEND:
        if (f->assign.deadline_ms && now_ms >= f->assign.deadline_ms) {
            if (f->assign.tries < FLAP_ASSIGN_SENDS) {
                if (assign_send(f)) f->assign.tries++;
                f->assign.deadline_ms = now_ms + FLAP_ASSIGN_SEND_MS;
            } else {                    // sent enough: give the reports the rest of the window
                f->assign.phase = FLAP_ASSIGN_VERIFY;
                f->assign.deadline_ms = now_ms + FLAP_ASSIGN_VERIFY_MS;
                snprintf(f->assign.status, sizeof f->assign.status,
                         "Schlüssel gesendet (keine Quittung), warte auf Bestätigung durch einen Report");
            }
        }
        break;
    case FLAP_ASSIGN_VERIFY:
        if (!f->assign.deadline_ms) f->assign.deadline_ms = now_ms + FLAP_ASSIGN_VERIFY_MS;
        else if (now_ms >= f->assign.deadline_ms) {
            // it has the key but nothing to report yet (an unused flap: about once an hour).
            // Dropped now, no key would read it any more
            if (f->assign.acked && !f->assign.heard) break;
            f->assign.phase = FLAP_ASSIGN_IDLE;
            f->assign.deadline_ms = 0;
            if (f->assign.failed < FLAP_ASSIGN_AUTO_TRIES) f->assign.failed++;
            f->assign.auto_ms = now_ms + (f->assign.failed < FLAP_ASSIGN_AUTO_TRIES ? FLAP_ASSIGN_AUTO_RETRY_MS
                                                                                    : FLAP_ASSIGN_AUTO_REST_MS);
            snprintf(f->assign.status, sizeof f->assign.status,
                     "fehlgeschlagen: kein Report mit dem neuen Schlüssel (die Suche läuft weiter)");
            flog(f, "ASSIGN gave up: no report decoded with the assigned key");
        }
        break;
    default:
        break;
    }
}

// While the flap may have the new key already, the hub does not know its session yet: a command
// with the old key would only be lost, and one in the way of the key frame would delay it.
static bool assign_holds(const flap_t *f)
{
    return f->assign.phase == FLAP_ASSIGN_SEND || (f->assign.phase == FLAP_ASSIGN_VERIFY && f->assign.acked);
}

// Sends the key frame and waits for its acknowledgement. False if the radio did not take it.
static bool assign_start(flap_t *f, const uint8_t master[16], int64_t now_ms)
{
    memcpy(f->assign.master, master, 16);
    f->assign.acked = f->assign.heard = false;
    f->assign.tries = 0;
    if (!assign_send(f)) return false;
    f->assign.tries = 1;
    list_interrupt(f, now_ms);          // the chips are read again with the new key
    f->assign.phase = FLAP_ASSIGN_SEND;
    f->assign.deadline_ms = now_ms + FLAP_ASSIGN_SEND_MS;
    snprintf(f->assign.status, sizeof f->assign.status,
             "Schlüsselrahmen gesendet, warte auf Quittung der Klappe");
    flog(f, "ASSIGN key frame sent, awaiting acknowledgement");
    return true;
}

// Whether the session of the flap needs a key from the hub: its reports show a flap using
// records, and no key reaches its longest ones (the curfew).
static bool assign_wanted(const flap_t *f)
{
    bool known = f->st.records.key.valid;       // it used records before: one report will do
    for (unsigned i = 0; !known && i < FLAP_LEARNT_KEYS; i++) known = f->st.learnt[i].valid;
    if (known ? !f->ks.saw_status && !f->ks.saw_passage : !f->ks.saw_status || !f->ks.saw_passage) return false;
    if (f->ks.verify) return false;             // a key learnt before is being checked
    return memcmp(f->st.records.key.hdr, f->ks.hdr, 2) || !flap_curfew_entry_verified(f, 3);
}

// Assigns a key without being asked, as soon as nothing else is on its way to the flap.
static void assign_auto_tick(flap_t *f, int64_t now_ms)
{
    if (!f->ops.random || f->assign.phase != FLAP_ASSIGN_IDLE || now_ms < f->assign.auto_ms) return;
    if (!assign_wanted(f) || flap_busy_briefly(f)) return;
    uint8_t master[16];
    f->ops.random(f->ops.ctx, master, sizeof master);
    if (!assign_start(f, master, now_ms)) {     // listening mode, or the radio is busy
        f->assign.auto_ms = now_ms + FLAP_ASSIGN_AUTO_BUSY_MS;
        return;
    }
    flog(f, "ASSIGN session %02x%02x had no full key: the hub assigns one", f->ks.hdr[0], f->ks.hdr[1]);
}

void flap_assign_key(flap_t *f, const uint8_t master[16], int64_t now_ms)
{
    if (f->assign.phase != FLAP_ASSIGN_IDLE) {
        snprintf(f->assign.status, sizeof f->assign.status, "eine Schlüsselvergabe läuft bereits");
        return;
    }
    if (!assign_start(f, master, now_ms)) {
        snprintf(f->assign.status, sizeof f->assign.status,
                 "Schlüsselrahmen konnte nicht gesendet werden (Funk belegt oder Mithören aktiv)");
        flog(f, "ASSIGN could not send the key frame");
    }
}

void flap_assign_status(const flap_t *f, char *out, size_t size)
{
    snprintf(out, size, "%s", f->assign.status);
}

bool flap_assign_busy(const flap_t *f)
{
    return f->assign.phase != FLAP_ASSIGN_IDLE;
}

void flap_key_search(const flap_t *f, char *out, size_t size)
{
    static const uint8_t none[2] = { 0, 0 };
    bool ready = flap_command_key_ready(f);
    if (!memcmp(f->ks.hdr, none, 2)) {
        snprintf(out, size, "%s", ready ? "not needed" : "waiting for a first report: use the flap once");
        return;
    }
    switch (f->ks.state) {
    case KS_WAIT:
        if (f->ks.verify) snprintf(out, size, "key learnt before: checked at the next use of the flap");
        else if (ready) snprintf(out, size, "not needed");
        else if (f->ks.first_ms) snprintf(out, size, "about to start");
        else snprintf(out, size, "waiting for the flap to be used");
        break;
    case KS_SEARCH:
        if (f->ks.taken) snprintf(out, size, "request accepted, waiting for the answer");
        else snprintf(out, size, "searching: request %u, round %u of %u", (f->ks.tries ? f->ks.tries - 1u : 0u) % 256 + 1,
                      (f->ks.tries ? f->ks.tries - 1u : 0u) / 256 + 1, KS_TRIES / 256);
        break;
    case KS_REQUEST: snprintf(out, size, "asking for the memory of the flap"); break;
    case KS_LIST: snprintf(out, size, "reading the memory of the flap: place %u", f->ks.places); break;
    case KS_CLOCK: snprintf(out, size, "key found, setting the clock of the flap"); break;
    default: snprintf(out, size, "%s", ready ? "done" : "stopped without finding the key"); break;
    }
}

// ---- the answers ----

// A report which is not a passage or a status.
static void ks_answer(flap_t *f, const uint8_t *b, size_t n)
{
    char hex[2 * 80 + 1];
    ks_hex(b, n < 80 ? n : 80, hex, sizeof hex);
    flog(f, "KEYSEARCH report %s", hex);
    if (f->ks.state < KS_SEARCH || f->ks.state > KS_LIST || !ks_has(f, 6) || !ks_has(f, 7)) return;
    const uint8_t *k = f->ks.k;
    uint8_t len = b[6] ^ k[6], type = b[7] ^ k[7];
    if (type == 0x00 && len == 0x0b) {
        if (f->ks.state == KS_SEARCH) {
            // the acknowledgement of a request 02xx sent with key byte 9 taken as 0: its number
            // came back as xx at 9 and 02 ^ k9 at 10. With byte 10 of the key (assumed from a
            // number below 256) it is one of the latest requests; else the latest is taken
            if (!f->ks.tries) return;
            uint8_t k10 = f->ks.k10_sent;
            uint8_t k9 = b[10] ^ 0x02 ^ k10;
            uint8_t x = b[9] ^ k9;
            uint8_t ago = (uint8_t)(f->ks.tries - 1 - x);
            if (ago > 2 || ago >= f->ks.tries) {
                x = (uint8_t)(f->ks.tries - 1);
                k9 = b[9] ^ x;
                k10 = b[10] ^ 0x02 ^ k9;
            }
            ks_set(f, 9, k9);
            ks_set(f, 10, k10);
            f->ks.maybe &= ~(1u << 9 | 1u << 10);
            // its checksum, XORed with x, was right: x is the XOR of the errors of the key bytes
            // 9 (taken as 0), 10 and 11..13; the last ones stay in every command
            f->ks.tfold = x ^ k9 ^ (f->ks.k10_sent ^ k10);
            f->ks.state = KS_REQUEST;
            f->ks.tries = 0;
            f->ks.wait = 0;
            flog(f, "KEYSEARCH memory request %04x answered: key bytes 9, 10 found, fold %02x", 0x0200 + x,
                 f->ks.tfold);
        } else if (f->ks.state == KS_REQUEST) {
            flog(f, "KEYSEARCH the memory request was answered");
        }
        // a memory record second, after the acknowledgement: its number at 21, 22
        // (any number does where the key is not known there: the flap does not check it)
        size_t o = LONG_HEADER + len + 1u;
        f->ks.taken = false;
        if (n >= o + 0x12 + 1 && (!ks_has(f, (unsigned)o) || (b[o] ^ k[o]) == 0x12)) {
            f->ks.places = 0;
            f->ks.ack_number = 1;
            if (ks_has(f, (unsigned)o + 3) && ks_has(f, (unsigned)o + 4)) {
                f->ks.ack_number = (uint16_t)((b[o + 3] ^ k[o + 3]) | (b[o + 4] ^ k[o + 4]) << 8);
            }
            f->ks.ack_due = true;
            f->ks.state = KS_LIST;
            f->ks.idle = 0;
            f->ks.wait = 0;
            flog(f, "KEYSEARCH memory record %04x comes second: acknowledging it", f->ks.ack_number);
        }
        return;
    }
    if (type != 0x11 || len != 0x12 || n != 26 || f->ks.state < KS_REQUEST) return;
    // a memory record first in its report: target 15..21, value 22, place 23, end 24
    uint16_t number = (uint16_t)((b[9] ^ k[9]) | (b[10] ^ k[10]) << 8);
    bool empty = true;
    for (unsigned i = 15; i < 19; i++) empty = empty && b[i] == k[i];
    if (empty) {
        // an empty place, or the flap itself: 00 x6 07
        if (!ks_has(f, 19)) ks_set(f, 19, b[19]);
        if (!ks_has(f, 20)) ks_set(f, 20, b[20]);
        if (!ks_has(f, 21)) ks_set(f, 21, b[21] ^ 0x07);
        if (ks_open(f, 22)) ks_set(f, 22, b[22] ^ 0x06);    // the value of an empty place
    }
    if (!ks_has(f, 24)) ks_set(f, 24, b[24]);       // the end of a place, 0
    // the places come in turn, the flap's own (0) second in the answer: this one is 1, 2, ...
    f->ks.places++;
    if (!ks_has(f, 23)) ks_guess(f, 23, b[23] ^ (uint8_t)f->ks.places);
    char target[15];
    uint8_t plain[26];
    for (unsigned i = 15; i < 26; i++) plain[i] = ks_has(f, i) ? b[i] ^ k[i] : 0;
    ks_hex(plain + 15, 7, target, sizeof target);
    // the checksum: XOR of 4..24 but 5, and 0xbe; what is left is the errors of the time key
    uint8_t x = 0xbe;
    for (unsigned i = 4; i < 25; i++) {
        if (i != 5) x ^= b[i] ^ k[i];
    }
    flog(f, "KEYSEARCH memory record %04x: target %s value %02x place %02x end %02x, checksum off by %02x", number,
         target, plain[22], plain[23], plain[24], (uint8_t)(x ^ plain[25]));
    f->ks.ack_number = number;
    f->ks.ack_due = true;
    f->ks.state = KS_LIST;
    f->ks.idle = 0;
    f->ks.wait = 0;
}

void flap_checkin(flap_t *f, const uint8_t *b, size_t n, flap_time_t t, int64_t now_ms)
{
    if (n >= 1 && b[0] == 0x08) ks_checkin(f, b, n, t, now_ms);
    if (n < 6 || b[0] != 0x08) return;
    uint8_t adc = b[3], hr = b[4], mn = b[5];
    if (f->st.battery_mv && !f->st.battery.adc) {
        // the ADC which goes with the voltage of the report
        f->st.battery.adc = adc;
        f->dirty = true;
    }
    if (f->checkin.mv_ms && now_ms - f->checkin.mv_ms < 3 * 3600 * 1000LL) return;
    bool first = !f->st.battery.valid || !f->checkin.published_ms;
    int moved = abs((int)adc - (int)(f->st.battery_mv ? f->st.battery.adc : f->checkin.published_adc));
    if (!first && moved < 2 && now_ms - f->checkin.published_ms < 15 * 60 * 1000LL) return;
    f->st.battery.valid = true;
    if (f->st.battery_mv) {
        // The scale of the ADC does not hold for every flap (seen: 0.47 V too much), so a voltage
        // from a report is kept, and only moved as much as the ADC did: 22.5 mV per step.
        int mv = f->st.battery_mv + ((int)adc - (int)f->st.battery.adc) * 45 / 2;
        f->st.battery_mv = (uint16_t)(mv < 1 ? 1 : mv);
    }
    f->st.battery.adc = adc;
    if (hr < 24 && mn < 60) snprintf(f->st.battery.clock, sizeof f->st.battery.clock, "%02u:%02u", hr, mn);
    else f->st.battery.clock[0] = '\0';
    format_time(f->st.battery.time, t);
    f->checkin.published_ms = now_ms;
    f->checkin.published_adc = adc;
    if (first || moved >= 2) {
        flog(f, "BATTERY %.2fV (%d%%, adc=%u) from the check-in, clock=%s", flap_battery_volts(f),
             flap_battery_pct(f), adc, f->st.battery.clock);
    }
    publish(f, FLAP_PUB_BATTERY, 0);
}

// Acknowledges the first record of a report with the command key, as the Sure hub does: a
// flap left without it keeps the record waiting (flags bit 0 at every check-in, each answered by
// an empty frame, logged "resync") and sends it again. A reading acknowledges its own records and
// returns before this is reached, but the flap's other records (a passage made meanwhile) still
// reach here and must be acknowledged during a reading too, or the flap resyncs one for good and
// the reading deadlocks. The same record heard again within 15 s is not acknowledged twice.
static void ack_report(flap_t *f, const uint8_t *b, size_t n, int64_t now_ms)
{
    if (!flap_command_key_ready(f) || !f->utc || f->probe.pending) return;
    if (f->assign.phase == FLAP_ASSIGN_SEND) return;    // its key frame waits for the radio
    // the keysearch acknowledges its own, until it has the whole key and only sets the clock
    if (!memcmp(f->ks.hdr, b + 2, 2) && f->ks.state != KS_DONE && f->ks.state != KS_CLOCK) return;
    const rec_key_t *key = &f->st.records.key;
    if (n < 19 || b[2] != key->hdr[0] || b[3] != key->hdr[1]) return;
    if ((uint8_t)(b[4] ^ key->k[4]) != (uint8_t)(n - 2)) return;
    uint8_t type = b[7] ^ key->k[7];
    if (type == 0x00) return;                                   // an acknowledgement needs none
    // the flap sends this before the next record of a reading, which waits from now on
    if (f->list.step == 2) f->list.deadline_ms = now_ms + FLAP_LIST_STEP_MS;
    uint16_t number = (uint16_t)((b[9] ^ key->k[9]) | (b[10] ^ key->k[10]) << 8);
    if (number == f->rec_ack.number && type == f->rec_ack.type && now_ms - f->rec_ack.at_ms < 15000) return;
    uint8_t frame[REC_ACK_LEN];
    rec_build_ack_of(key, number, f->utc, type, frame);
    if (!f->ops.send_record || !f->ops.send_record(f->ops.ctx, frame, sizeof frame, true, false)) return;
    f->rec_ack.number = number;
    f->rec_ack.type = type;
    f->rec_ack.at_ms = now_ms;
    flog(f, "RECORD %04x (type %02x) acknowledged", number, type);
}

void flap_handle_frame(flap_t *f, const uint8_t *b, size_t n, flap_time_t t, int64_t now_ms)
{
    if (n < 12 || n > 127 || b[0] != 0x01) return;
    assign_on_report(f, b, n, now_ms);      // an assigned key, confirmed here, is installed before decoding
    ks_report(f, b, n, t);
    flap_session_t *s = learn_key(f, b, n, t);
    bool probed = f->probe.pending;
    if (probed) probe_report(f, b, n, now_ms);
    read_joined_passages(f, b, n, t);
    if (list_report(f, b, n, now_ms, t)) return;    // a reading acknowledges its own records here
    if (!probed) ack_report(f, b, n, now_ms);       // the flap's other records, reading or not
    if (f->list.step && now_ms >= f->list.shown_ms) {
        // the flap answers a reading with something else: tell what, at most every 5 s
        uint8_t p[REC_KEY_LEN] = { 0 };
        char text[160];
        if (describe_report(f, b, n, p, text, sizeof text)) {
            f->list.shown_ms = now_ms + 5000;
            flog(f, "CHIPS: answer not understood, %s", text);
        }
    }
    if (hear_time_ack(f, b, n)) return;
    if (hear_curfew_write_ack(f, b, n)) return;
    if (hear_bare_ack(f, b, n)) return;
    if (hear_report(f, b, n, t)) return;    // a setting, not passages
    if (hear_battery(f, b, n, t, now_ms)) return;
    if (rec_report_type(&f->st.records.key, b, n) == REC_LEARNT) {
        // a pet was added with the button of the flap, which then reports its chip: reading the
        // memory gives its place and access, and adds it as a pet
        flog(f, "CHIPS: a pet was added at the flap");
        flap_connected(f, now_ms);
        return;
    }
    if (rec_report_type(&f->st.records.key, b, n) == REC_CURFEW) {
        // the flap replays its stored curfew record on its own (resync); the Sure hub simply hears
        // it. Take the reading without having asked -- the active "read" button (flap_read_curfew)
        // still works, this just also catches an unasked record, so a passive check-in is enough.
        apply_curfew_reading(f, b, n);
        flap_connected(f, now_ms);
        return;
    }
    if (is_long_report(n)) {
        // with the command key, other records are told apart from passages
        int type = rec_report_type(&f->st.records.key, b, n);
        if (type >= 0 && type != REC_PASSAGE) return;
        // without the key of the session, a setting command heard just before still tells the
        // echo of a setting from a passage
        if (type < 0 && rec_first_record(&f->learn, b, n) == REC_FIRST_OTHER) return;
        // the key bytes worked out from the reports (keysearch) also tell the first record's type
        if (type < 0 && !memcmp(f->ks.hdr, b + 2, 2) && ((f->ks.known >> 7) & 1) && (b[7] ^ f->ks.k[7]) != 0x13) return;
        // learn_key made this session the active one; its byte 4 gives the length
        if (b[4] == (uint8_t)((n - 2) ^ f->st.sessions[f->st.active].k[4])) handle_long_report(f, b, n, t);
        return;
    }
    {
        // a report of a kind nothing above reads: kept for diagnosis, decoded right away if the
        // key already reaches it, or later by replay_pending otherwise
        unsigned i = remember(f, "data", b, n);
        if (f->st.records.key.valid && try_log(f, &f->st.records.key, &f->pending.frame[i], "")) {
            f->pending.logged[i] = true;
            return;
        }
    }
    if (!s || b[4] != (uint8_t)((n - 2) ^ s->k[4])) return;
    const uint8_t *k = s->k;
    unsigned reg = ((b[6] ^ k[6]) << 8) | (b[7] ^ k[7]);
    unsigned rlen = b[9] ^ k[9];

    // 24B movement trigger: remembered for the named pet frame that follows
    if (n == 24 && reg == 1024 && rlen == 13) {
        unsigned hr = has_k(s, 11) ? (unsigned)(b[11] ^ k[11]) : 99;
        unsigned mn = has_k(s, 12) ? (unsigned)(b[12] ^ k[12]) : 99;
        if (hr < 24 && mn < 60) snprintf(f->last24_time, sizeof f->last24_time, "%02u:%02u", hr, mn);
        else snprintf(f->last24_time, sizeof f->last24_time, "??:??");
        f->last24_dir = has_k(s, 13) ? (b[13] ^ k[13]) : -1;
        return;
    }

    if (is_duplicate(f, b + 4, n - 4, now_ms)) return;

    // 12B lock mode (reg 36)
    if (n == 12 && reg == 36 && rlen == 1 && has_k(s, 10)) {
        int code = b[10] ^ k[10];
        if (code < FLAP_LOCK_COUNT) {
            f->st.lock_mode = (int8_t)code;
            f->dirty = true;
            flog(f, "LOCK MODE -> %s (code %d)", flap_lock_name(code), code);
            if (f->pending_target >= 0 && code != f->pending_target) {
                char reason[80];
                snprintf(reason, sizeof reason, "flap reported %s instead of %s",
                         flap_lock_name(code), flap_lock_name(f->pending_target));
                fail_cmd(f, reason, -1);
                return;
            }
            f->pending_target = -1;
            snprintf(f->cmd_status, sizeof f->cmd_status, "confirmed");
            publish(f, FLAP_PUB_LOCK, 0);
        }
        return;
    }

    // 14B/16B battery + clock (reg 33)
    if (reg == 33 && (rlen == 3 || rlen == 5) && n >= 13 && has_k(s, 10) && has_k(s, 11)) {
        uint8_t adc = b[10] ^ k[10];
        unsigned hr = b[11] ^ k[11];
        unsigned mn = has_k(s, 12) ? (unsigned)((b[12] ^ k[12]) & 0x7F) : 0;
        f->st.battery.valid = true;
        f->st.battery.adc = adc;
        f->st.battery_mv = 0;
        if (hr < 24 && mn < 60) snprintf(f->st.battery.clock, sizeof f->st.battery.clock, "%02u:%02u", hr, mn);
        else f->st.battery.clock[0] = '\0';
        format_time(f->st.battery.time, t);
        f->dirty = true;
        flog(f, "BATTERY %.2fV (%d%%, adc=%u) clock=%s", flap_battery_volts(f), flap_battery_pct(f),
             adc, f->st.battery.clock);
        if (rlen == 5 && n >= 16 && has_k(s, 13)) {
            int code = b[13] ^ k[13];
            if (code < FLAP_LOCK_COUNT) {
                f->st.lock_mode = (int8_t)code;
                publish(f, FLAP_PUB_LOCK, 0);
            }
        }
        publish(f, FLAP_PUB_BATTERY, 0);
        return;
    }

    // 17B curfew schedule (reg 519)
    if (n == 17 && reg == 519 && rlen == 6 &&
        has_k(s, 10) && has_k(s, 11) && has_k(s, 12) && has_k(s, 13)) {
        uint8_t code = b[10] ^ k[10], fh = b[11] ^ k[11], fm = b[12] ^ k[12], th = b[13] ^ k[13];
        uint8_t tm = has_k(s, 14) ? (b[14] ^ k[14]) : 0;
        if (fh < 24 && fm < 60 && th < 24 && tm < 60) {
            f->st.curfew.valid = true;
            f->st.curfew.state_code = code;
            f->st.curfew.lock_min = (uint16_t)(fh * 60 + fm);
            f->st.curfew.unlock_min = (uint16_t)(th * 60 + tm);
            f->dirty = true;
            flog(f, "CURFEW -> state %u (%02u:%02u -> %02u:%02u)", code, fh, fm, th, tm);
            publish(f, FLAP_PUB_ALL, 0);
        }
        return;
    }

    // 27B hourly curfew telemetry (reg 634)
    if (n == 27 && reg == 634 && rlen == 16 && has_k(s, 10)) {
        f->st.flap_curfew = (b[10] ^ k[10]) == 0x02 ? FLAP_CURFEW_OPEN : FLAP_CURFEW_LOCKED;
        f->dirty = true;
        publish(f, FLAP_PUB_ALL, 0);
        return;
    }

    // 14B named pet follow-up (reg 528 + 3*(slot-1))
    if (n == 14 && reg >= 528 && (reg - 528) % 3 == 0 && rlen == 3) {
        unsigned slot = (reg - 528) / 3 + 1;
        if (slot > 255) return;
        int dir_byte = f->last24_dir >= 0 ? f->last24_dir : has_k(s, 12) ? (b[12] ^ k[12]) : 0x61;
        int low = dir_byte & 0x0F;
        flap_dir_t dir = FLAP_DIR_IN;
        if (low == 0 || low == 5) {
            dir = FLAP_DIR_LOOKED_IN;
        } else if (low == 2) {
            dir = FLAP_DIR_OUT;
        } else if (f->cfg.toggle_on_in) {
            int lock = f->st.lock_mode;
            bool blocked = lock == FLAP_LOCK_KEEP_IN || lock == FLAP_LOCK_LOCKED ||
                           (lock == FLAP_LOCK_CURFEW && flap_in_curfew(f, t));
            if (blocked) {
                f->pending_unknown_exits = 0;
            } else if (slot <= FLAP_MAX_PETS && f->st.location[slot - 1] == FLAP_LOC_INSIDE) {
                if (f->pending_unknown_exits > 0) f->pending_unknown_exits--;
                else dir = FLAP_DIR_OUT;
            }
        }
        emit_pet(f, t, dir, (int)slot, f->last24_time[0] ? f->last24_time : "??:??", false);
        return;
    }

    // 20B unknown pet exit (reg 621)
    if (n == 20 && reg == 621 && rlen == 9 && has_k(s, 10) && has_k(s, 11)) {
        unsigned hr = b[10] ^ k[10], mn = b[11] ^ k[11];
        if (hr < 24) {
            char ft[6];
            if (mn < 60) snprintf(ft, sizeof ft, "%02u:%02u", hr, mn);
            else snprintf(ft, sizeof ft, "%02u:??", hr);
            emit_pet(f, t, FLAP_DIR_OUT, 0, ft, false);
        }
    }
}
