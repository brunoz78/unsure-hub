// Host unit tests for assigning a command key: the record-layer key builder and validator
// (src/record.c) and the flap-level assignment flow (src/flap.c).
//
//   gcc -std=gnu11 -Wall -Wextra -Werror -I src src/flap.c src/record.c src/surenet_key.c test/test_assign.c -lm -o test_assign && ./test_assign
#include "flap.h"
#include "record.h"
#include "surenet_key.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __func__, __LINE__, #c); exit(1); } } while (0)

// Seals a plaintext report the way a flap on command key `master` would: frame byte i is
// p[i] ^ keystream[i-2]. Only bytes 4.. are enciphered; 0,1 are type and sequence, 2,3 the
// session header, 5 the session's constant byte.
static void seal_report(const uint8_t *master, const uint8_t hdr[2], uint8_t raw5, uint8_t seq,
                        const uint8_t *plain, size_t n, uint8_t *out)
{
    uint8_t ks[64] = { 0 };
    sn_keystream(ks, sizeof ks, master);
    out[0] = 0x01;
    out[1] = seq;
    out[2] = hdr[0];
    out[3] = hdr[1];
    for (size_t i = 4; i < n; i++) out[i] = (uint8_t)(plain[i] ^ ks[i - 2]);
    out[5] = raw5;
}

// A plausible report whose first record is a setting: the shape rec_read_report accepts.
static size_t make_setting_report(uint8_t *plain, size_t n)
{
    memset(plain, 0, n);
    plain[4] = (uint8_t)(n - 2);        // total length
    plain[6] = 18;                      // first record length (RECORD_LEN)
    plain[7] = 0x11;                    // TYPE_SETTING
    plain[8] = 0;
    plain[9] = 0x07; plain[10] = 0x00;  // a record number
    return n;
}

static void test_key_from_master_decodes_report(void)
{
    uint8_t master[16];
    for (int i = 0; i < 16; i++) master[i] = (uint8_t)(0x31 + i);
    const uint8_t hdr[2] = { 0x5a, 0x17 };
    uint8_t raw5 = 0x3c;
    uint8_t plain[40], frame[40];
    size_t n = make_setting_report(plain, sizeof plain);
    seal_report(master, hdr, raw5, 0x42, plain, n, frame);

    rec_key_t key;
    rec_key_from_master(&key, master, hdr, raw5);
    CHECK(key.valid && key.hdr[0] == 0x5a && key.hdr[1] == 0x17 && key.raw5 == 0x3c);
    CHECK(rec_key_fits(&key, frame, n));

    rec_setting_t s;
    CHECK(rec_read_report(&key, frame, n, &s));     // the real decoder accepts it too
    CHECK(s.number == 0x0007);
}

static void test_wrong_master_is_rejected(void)
{
    uint8_t master[16], other[16];
    for (int i = 0; i < 16; i++) { master[i] = (uint8_t)(0x31 + i); other[i] = (uint8_t)(0x80 + i); }
    const uint8_t hdr[2] = { 0x5a, 0x17 };
    uint8_t plain[40], frame[40];
    size_t n = make_setting_report(plain, sizeof plain);
    seal_report(master, hdr, 0x3c, 0x42, plain, n, frame);

    rec_key_t key;                                  // built from the wrong key, same session header
    rec_key_from_master(&key, other, hdr, 0x3c);
    CHECK(!rec_key_fits(&key, frame, n));           // length/type will not line up
    rec_setting_t s;
    CHECK(!rec_read_report(&key, frame, n, &s));
}

// ---- the flap-level assignment flow against a simulated flap ----

static uint8_t probe[64];       // the last frame the hub queued as a background probe
static size_t probe_n;
static int probe_count;
static uint8_t set_key_hdr[2], set_key_k[8], set_key_chk12;     // the radio key the hub installed
static int set_key_count;
static void lg(void *c, const char *m) { (void)c; (void)m; }
static void pub(void *c, flap_pub_t w, int s) { (void)c; (void)w; (void)s; }
static bool send_probe(void *c, const uint8_t *fr, size_t n) {
    (void)c; memcpy(probe, fr, n); probe_n = n; probe_count++; return true;
}
static void sk(void *c, const uint8_t hdr[2], const uint8_t k4_11[8], uint8_t chk12) {
    (void)c; memcpy(set_key_hdr, hdr, 2); memcpy(set_key_k, k4_11, 8); set_key_chk12 = chk12; set_key_count++;
}

static flap_ops_t make_ops(void)
{
    flap_ops_t ops = { 0 };
    ops.publish = pub;
    ops.log = lg;
    ops.send_probe = send_probe;
    ops.set_key = sk;
    return ops;
}

// The deep key derived from an assigned master reaches a report's curfew entries, which the
// command key alone never does.
static void test_deep_key_from_master_reaches_curfew(void)
{
    uint8_t master[16];
    for (int i = 0; i < 16; i++) master[i] = (uint8_t)(0x31 + i);
    const uint8_t hdr[2] = { 0x77, 0x04 };
    rec_key_t key;
    rec_key_from_master(&key, master, hdr, 0x2b);
    rec_deep_key_t deep;
    rec_deep_key_from_master(&deep, master, hdr, 0x2b);

    CHECK(deep.valid && deep.hdr[0] == 0x77 && deep.hdr[1] == 0x04 && deep.raw5 == 0x2b);
    CHECK(deep.reach == REC_DEEP_KEY_LEN);
    uint8_t ks[REC_DEEP_KEY_LEN];
    sn_keystream(ks, sizeof ks, master);
    for (int i = 4; i < REC_DEEP_KEY_LEN; i++) CHECK(deep.k[i] == ks[i - 2]);    // incl. well past the command key
    for (int i = 4; i < REC_KEY_LEN; i++) CHECK(deep.k[i] == key.k[i]);          // overlaps the command key
    for (int n = 0; n < 4; n++) CHECK(rec_curfew_entry_verified(&key, &deep, n));
    bool any = false;
    for (int n = 0; n < 4; n++) any |= rec_curfew_entry_verified(&key, NULL, n);
    CHECK(!any);
}

static void test_assign_installs_on_confirming_report(void)
{
    flap_cfg_t cfg = { 0 };
    flap_ops_t ops = make_ops();
    flap_t f;
    flap_init(&f, &cfg, &ops, NULL);
    probe_count = 0;
    set_key_count = 0;

    uint8_t master[16];
    for (int i = 0; i < 16; i++) master[i] = (uint8_t)(0x31 + i);
    int64_t now = 1000;
    flap_assign_key(&f, master, now);
    CHECK(flap_assign_busy(&f));
    CHECK(probe_count == 1);                        // the key frame was queued
    CHECK(probe_n == SN_KEY_FRAME_LEN && probe[0] == 0x0e);
    for (int i = 0; i < 16; i++) CHECK(probe[2 + i] == (uint8_t)(master[i] ^ SN_KEY_MASK[i]));

    flap_background_acked(&f);                       // the flap acknowledged the key frame

    // the flap, now on the new key, sends a report in a session of its choosing
    const uint8_t hdr[2] = { 0x77, 0x04 };
    uint8_t plain[46], frame[46];
    size_t n = make_setting_report(plain, sizeof plain);
    seal_report(master, hdr, 0x2b, 0x55, plain, n, frame);
    flap_time_t t = { 0 };
    flap_handle_frame(&f, frame, n, t, now + 2000);

    CHECK(!flap_assign_busy(&f));                    // confirmed and installed
    CHECK(f.st.records.key.valid);
    CHECK(f.st.records.key.hdr[0] == 0x77 && f.st.records.key.hdr[1] == 0x04);
    char st[96]; flap_assign_status(&f, st, sizeof st);
    CHECK(strstr(st, "erfolgreich"));
    // the installed key reads the flap's reports
    rec_setting_t s;
    CHECK(rec_read_report(&f.st.records.key, frame, n, &s));

    // we dictated the key, so the session is verified and proven outright -- no even/odd-hour
    // clock dance needed, unlike a searched key
    CHECK(flap_key_verified(&f));
    CHECK(flap_key_proven(&f));
    // the deep key was derived from the master and reaches a report's curfew entries
    CHECK(f.deep.key.valid && f.deep.key.reach == REC_DEEP_KEY_LEN);
    CHECK(f.deep.key.hdr[0] == 0x77 && f.deep.key.hdr[1] == 0x04);
    CHECK(rec_curfew_entry_verified(&f.st.records.key, &f.deep.key, 3));
    // the radio key was installed (so the register-based clock sync and lock commands work)
    CHECK(set_key_count >= 1);
    CHECK(set_key_hdr[0] == 0x77 && set_key_hdr[1] == 0x04);
    uint8_t ks[REC_KEY_LEN];
    sn_keystream(ks, sizeof ks, master);
    for (int i = 4; i <= 11; i++) CHECK(set_key_k[i - 4] == ks[i - 2]);
    uint8_t chk = 0x2c;
    for (int i = 4; i <= 11; i++) chk ^= ks[i - 2];
    CHECK(set_key_chk12 == chk);
}

static void test_assign_times_out_without_confirmation(void)
{
    flap_cfg_t cfg = { 0 };
    flap_ops_t ops = make_ops();
    flap_t f;
    flap_init(&f, &cfg, &ops, NULL);

    uint8_t master[16];
    for (int i = 0; i < 16; i++) master[i] = (uint8_t)(0x31 + i);
    int64_t now = 1000;
    flap_assign_key(&f, master, now);
    flap_background_acked(&f);                       // moves to the verify phase

    // a report sealed with a DIFFERENT key must not confirm
    uint8_t other[16];
    for (int i = 0; i < 16; i++) other[i] = (uint8_t)(0x90 + i);
    const uint8_t hdr[2] = { 0x77, 0x04 };
    uint8_t plain[46], frame[46];
    size_t n = make_setting_report(plain, sizeof plain);
    seal_report(other, hdr, 0x2b, 0x55, plain, n, frame);
    flap_time_t t = { 0 };
    flap_handle_frame(&f, frame, n, t, now + 2000);
    flap_tick(&f, t, now + 2000);                    // starts the verify window
    CHECK(flap_assign_busy(&f));                     // still waiting
    CHECK(!f.st.records.key.valid);

    // past the verify window with no confirming report: give up, keysearch carries on
    flap_tick(&f, t, now + 2000 + FLAP_ASSIGN_VERIFY_MS + 1);
    CHECK(!flap_assign_busy(&f));
    CHECK(!f.st.records.key.valid);
    char st[96]; flap_assign_status(&f, st, sizeof st);
    CHECK(strstr(st, "fehlgeschlagen"));
}

// The deep key is rebuilt from the saved master on the next boot, so a records flap's curfew
// windows still decode after a restart without assigning the key again.
static void test_deep_key_restored_after_restart(void)
{
    flap_cfg_t cfg = { 0 };
    flap_ops_t ops = make_ops();
    flap_t f;
    flap_init(&f, &cfg, &ops, NULL);

    uint8_t master[16];
    for (int i = 0; i < 16; i++) master[i] = (uint8_t)(0x31 + i);
    flap_assign_key(&f, master, 1000);
    flap_background_acked(&f);
    const uint8_t hdr[2] = { 0x77, 0x04 };
    uint8_t plain[46], frame[46];
    size_t n = make_setting_report(plain, sizeof plain);
    seal_report(master, hdr, 0x2b, 0x55, plain, n, frame);
    flap_time_t t = { 0 };
    flap_handle_frame(&f, frame, n, t, 3000);
    CHECK(f.deep.key.valid && f.deep.key.reach == REC_DEEP_KEY_LEN);   // the live deep key

    // "reboot": a fresh flap loading the saved state rebuilds the deep key from the saved master
    flap_t g;
    flap_init(&g, &cfg, &ops, &f.st);
    CHECK(g.st.records.key.valid && g.st.records.key.hdr[0] == 0x77 && g.st.records.key.hdr[1] == 0x04);
    CHECK(g.deep.key.valid && g.deep.key.reach == REC_DEEP_KEY_LEN);
    CHECK(g.deep.key.hdr[0] == 0x77 && g.deep.key.hdr[1] == 0x04);
    CHECK(rec_curfew_entry_verified(&g.st.records.key, &g.deep.key, 3));
    CHECK(flap_curfew_offered(&g, false));        // the curfew menu is offered again

    // an old saved state (no master) still loads, just without a deep key, as before
    flap_state_t old = f.st;
    old.deep_master_valid = false;
    flap_t h;
    flap_init(&h, &cfg, &ops, &old);
    CHECK(h.st.records.key.valid && !h.deep.key.valid);
}

// ---- the hub assigning a key by itself ----

static const uint8_t OLD[16] = { 9, 8, 7, 6, 5, 4, 3, 2, 1, 11, 12, 13, 14, 15, 16, 17 };
static const uint8_t OLD_HDR[2] = { 0x31, 0x32 }, NEW_HDR[2] = { 0x77, 0x04 };
static uint8_t drawn;           // the next random key: 16 times this byte, counted up
static bool radio_free;
static int records_sent;
static void rnd(void *c, uint8_t *out, size_t n) { (void)c; memset(out, ++drawn, n); }
static bool probe_if_free(void *c, const uint8_t *fr, size_t n) { return radio_free && send_probe(c, fr, n); }
static bool send_rec(void *c, const uint8_t *fr, size_t n, bool bg, bool ro)
{
    (void)c; (void)fr; (void)n; (void)bg; (void)ro;
    records_sent++;
    return true;
}

static const flap_time_t NOW = { .valid = true, .hour = 12, .utc = 1798800000 };

static flap_t make_auto(const flap_state_t *saved)
{
    static flap_ops_t ops;
    static const flap_cfg_t cfg;
    ops = make_ops();
    ops.random = rnd;
    ops.send_probe = probe_if_free;
    ops.send_record = send_rec;
    flap_t f;
    flap_init(&f, &cfg, &ops, saved);
    probe_count = records_sent = 0;
    radio_free = true;
    return f;
}

static void hear(flap_t *f, const uint8_t *master, const uint8_t *hdr, bool status, int64_t ms)
{
    static uint8_t seq;
    uint8_t p[57] = { 0 }, b[57];
    size_t n = status ? 57 : 38;
    p[4] = (uint8_t)(n - 2);
    p[6] = status ? 0x18 : 0x1e;
    p[7] = status ? 0x0c : 0x13;
    p[9] = ++seq;
    if (status) p[31] = 0x18;
    else p[23] = p[24] = 2;             // a passage without a chip
    seal_report(master, hdr, 0x2b, seq, p, n, b);
    flap_handle_frame(f, b, n, NOW, ms);
}

static bool key_frame_of(uint8_t byte)
{
    for (int i = 0; i < 16; i++) {
        if (probe[2 + i] != (uint8_t)(byte ^ SN_KEY_MASK[i])) return false;
    }
    return probe_n == SN_KEY_FRAME_LEN && probe[0] == 0x0e;
}

// A flap never seen before: a status and a passage show that it uses records, then it gets a key.
static void test_auto_assign_to_a_new_flap(void)
{
    flap_t f = make_auto(NULL);
    flap_tick(&f, NOW, 1000);
    hear(&f, OLD, OLD_HDR, true, 2000);
    flap_tick(&f, NOW, 3000);
    CHECK(!probe_count);                // could still be another kind of flap
    hear(&f, OLD, OLD_HDR, false, 4000);
    flap_tick(&f, NOW, 5000);
    CHECK(probe_count == 1 && key_frame_of(drawn) && flap_assign_busy(&f));
    flap_background_acked(&f);
    uint8_t master[16];
    memset(master, drawn, 16);
    hear(&f, master, NEW_HDR, true, 9000);
    CHECK(!flap_assign_busy(&f) && flap_curfew_offered(&f, false));
    CHECK(f.list.wanted);               // its chips were never read: now they can be
    for (int i = 0; i < 100; i++) flap_tick(&f, NOW, 10000 + i * 60000);
    CHECK(probe_count == 1);            // nothing more to assign
}

static flap_state_t assigned_state(void)
{
    flap_t f = make_auto(NULL);
    flap_assign_key(&f, OLD, 1000);
    flap_background_acked(&f);
    hear(&f, OLD, OLD_HDR, true, 2000);
    CHECK(f.st.deep_master_valid);
    return f.st;
}

static void test_auto_assign_leaves_a_full_key_alone(void)
{
    flap_state_t st = assigned_state();
    flap_t f = make_auto(&st);
    for (int i = 1; i < 50; i++) {
        hear(&f, OLD, OLD_HDR, i % 2, i * 60000);
        flap_tick(&f, NOW, i * 60000 + 1000);
    }
    CHECK(!probe_count);
}

// A key which was searched, or learnt from another hub, does not reach the curfew. Only once a
// report shows that it still is the session of the flap.
static void test_auto_assign_completes_a_command_key(void)
{
    flap_state_t st = assigned_state();
    st.deep_master_valid = false;
    flap_t f = make_auto(&st);
    flap_tick(&f, NOW, 1000);
    CHECK(!probe_count);
    hear(&f, OLD, OLD_HDR, true, 2000);
    flap_tick(&f, NOW, 3000);
    CHECK(probe_count == 1);
}

static void test_auto_assign_in_a_new_session(void)
{
    flap_state_t st = assigned_state();
    flap_t f = make_auto(&st);
    static const uint8_t other[16] = { 77, 1, 2, 3 };
    hear(&f, other, NEW_HDR, true, 2000);       // one report will do: the flap is known
    flap_tick(&f, NOW, 3000);
    CHECK(probe_count == 1);
}

// The user asks for a new search right after an assignment: the pause following one does not hold.
static void test_auto_assign_when_the_key_is_searched_again(void)
{
    flap_t f = make_auto(NULL);
    flap_assign_key(&f, OLD, 1000);
    flap_background_acked(&f);
    hear(&f, OLD, OLD_HDR, true, 2000);
    CHECK(probe_count == 1 && !flap_assign_busy(&f));
    CHECK(flap_forget_key(&f));
    hear(&f, OLD, OLD_HDR, true, 4000);
    hear(&f, OLD, OLD_HDR, false, 5000);
    flap_tick(&f, NOW, 6000);
    CHECK(probe_count == 2 && key_frame_of(drawn));
}

static void test_auto_assign_waits_for_the_radio(void)
{
    flap_state_t st = assigned_state();
    st.deep_master_valid = false;
    flap_t f = make_auto(&st);
    radio_free = false;                 // busy, or in listening mode
    hear(&f, OLD, OLD_HDR, true, 2000);
    flap_tick(&f, NOW, 3000);
    char text[96];
    flap_assign_status(&f, text, sizeof text);
    CHECK(!probe_count && !flap_assign_busy(&f) && !text[0]);
    radio_free = true;
    f.time_set.pending = true;          // a command on its way goes first
    f.time_set.deadline_ms = 60000;
    flap_tick(&f, NOW, 3000 + FLAP_ASSIGN_AUTO_BUSY_MS);
    CHECK(!probe_count);
    f.time_set.pending = false;
    flap_tick(&f, NOW, 4000 + FLAP_ASSIGN_AUTO_BUSY_MS);
    CHECK(probe_count == 1);
}

// A flap which does not take the key: a few attempts, then one a day; the search goes on.
static void test_auto_assign_gives_up(void)
{
    flap_state_t st = assigned_state();
    st.deep_master_valid = false;
    flap_t f = make_auto(&st);
    int starts = 0;
    bool busy = false;
    for (int64_t ms = 0; ms < 20 * 3600000LL; ms += 5000) {
        if (ms % 300000 == 0) hear(&f, OLD, OLD_HDR, true, ms);
        flap_tick(&f, NOW, ms);
        f.time_set.pending = false;
        f.list.step = 0;
        if (flap_assign_busy(&f) && !busy) starts++;
        busy = flap_assign_busy(&f);
    }
    CHECK(starts == FLAP_ASSIGN_AUTO_TRIES && !busy);
    CHECK(flap_command_key_ready(&f));  // the key it had still is there
    for (int64_t ms = 20 * 3600000LL; ms < 30 * 3600000LL; ms += 5000) {
        flap_tick(&f, NOW, ms);
        f.list.step = 0;
        if (flap_assign_busy(&f) && !busy) starts++;
        busy = flap_assign_busy(&f);
    }
    CHECK(starts == FLAP_ASSIGN_AUTO_TRIES + 1);
}

// The flap took the key but has nothing to report for an hour: the key must not be dropped,
// nothing else would read the flap any more.
static void test_a_taken_key_is_kept_until_a_report(void)
{
    flap_t f = make_auto(NULL);
    flap_assign_key(&f, OLD, 1000);
    flap_background_acked(&f);
    for (int64_t ms = 2000; ms < 3600000; ms += 5000) flap_tick(&f, NOW, ms);
    CHECK(flap_assign_busy(&f));
    hear(&f, OLD, NEW_HDR, true, 3600000);
    CHECK(!flap_assign_busy(&f) && flap_curfew_offered(&f, false));
}

// While the flap may already have the new key, nothing goes out with the old one.
static void test_no_commands_with_the_old_key_meanwhile(void)
{
    flap_state_t st = assigned_state();
    flap_t f = make_auto(&st);
    hear(&f, OLD, OLD_HDR, true, 1000);
    f.list.wanted = true;
    static const uint8_t next[16] = { 55, 66, 77 };
    flap_assign_key(&f, next, 2000);
    flap_background_acked(&f);
    records_sent = 0;
    flap_set_time(&f, 3000, 0);
    CHECK(!f.time_set.pending);
    flap_read_curfew(&f, 3000);
    CHECK(f.curfew_read.queued);
    for (int i = 0; i < 20; i++) flap_tick(&f, NOW, 30000 + i * 5000);
    CHECK(!records_sent);
    hear(&f, next, NEW_HDR, true, 200000);
    flap_tick(&f, NOW, 201000);
    CHECK(records_sent && f.curfew_read.pending);       // it goes out now, with the new key
}

int main(void)
{
    test_auto_assign_to_a_new_flap();
    test_auto_assign_leaves_a_full_key_alone();
    test_auto_assign_completes_a_command_key();
    test_auto_assign_in_a_new_session();
    test_auto_assign_when_the_key_is_searched_again();
    test_auto_assign_waits_for_the_radio();
    test_auto_assign_gives_up();
    test_a_taken_key_is_kept_until_a_report();
    test_no_commands_with_the_old_key_meanwhile();
    test_key_from_master_decodes_report();
    test_wrong_master_is_rejected();
    test_deep_key_from_master_reaches_curfew();
    test_assign_installs_on_confirming_report();
    test_deep_key_restored_after_restart();
    test_assign_times_out_without_confirmation();
    printf("all assign tests passed\n");
    return 0;
}
