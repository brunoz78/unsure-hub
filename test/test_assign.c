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
static void lg(void *c, const char *m) { (void)c; (void)m; }
static void pub(void *c, flap_pub_t w, int s) { (void)c; (void)w; (void)s; }
static bool send_probe(void *c, const uint8_t *fr, size_t n) {
    (void)c; memcpy(probe, fr, n); probe_n = n; probe_count++; return true;
}

static flap_ops_t make_ops(void)
{
    flap_ops_t ops = { 0 };
    ops.publish = pub;
    ops.log = lg;
    ops.send_probe = send_probe;
    return ops;
}

static void test_assign_installs_on_confirming_report(void)
{
    flap_cfg_t cfg = { 0 };
    flap_ops_t ops = make_ops();
    flap_t f;
    flap_init(&f, &cfg, &ops, NULL);
    probe_count = 0;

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

int main(void)
{
    test_key_from_master_decodes_report();
    test_wrong_master_is_rejected();
    test_assign_installs_on_confirming_report();
    test_assign_times_out_without_confirmation();
    printf("all assign tests passed\n");
    return 0;
}
