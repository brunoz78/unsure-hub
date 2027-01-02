// Host unit tests for src/session.c.
//
//   gcc -std=gnu11 -Wall -Wextra -Werror -I src src/session.c test/test_session.c -o test_session && ./test_session
#include "session.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __func__, __LINE__, #c); exit(1); } } while (0)

static uint8_t mac[SESSION_MAC_LEN];

static void test_a_token_comes_back(void)
{
    char token[SESSION_TOKEN];
    session_format(token, 1800000000, mac);
    CHECK(strlen(token) == SESSION_TOKEN - 1);
    CHECK(!strncmp(token, "000000006b49d200.", 17));
    int64_t expiry = 0;
    uint8_t got[SESSION_MAC_LEN] = { 0 };
    CHECK(session_parse(token, &expiry, got));
    CHECK(expiry == 1800000000 && !memcmp(got, mac, sizeof mac));
}

static void test_anything_else_is_refused(void)
{
    char good[SESSION_TOKEN], bad[SESSION_TOKEN + 2];
    int64_t expiry;
    uint8_t got[SESSION_MAC_LEN];
    session_format(good, 1800000000, mac);
    CHECK(!session_parse("", &expiry, got));
    for (size_t i = 0; i < strlen(good); i++) {    // one character wrong, anywhere
        strcpy(bad, good);
        bad[i] = 'g';
        CHECK(!session_parse(bad, &expiry, got));
    }
    strcpy(bad, good);
    bad[strlen(bad) - 1] = '\0';
    CHECK(!session_parse(bad, &expiry, got));
    strcpy(bad, good);
    strcat(bad, "0");
    CHECK(!session_parse(bad, &expiry, got));
    strcpy(bad, good);
    bad[0] = 'f';    // a negative time
    CHECK(!session_parse(bad, &expiry, got));
}

static void test_it_ends(void)
{
    CHECK(session_fresh(1000, 999));
    CHECK(!session_fresh(1000, 1000));
    CHECK(session_fresh(1800000000, 12));                         // after a restart, no clock yet
    CHECK(!session_fresh(12 + SESSION_LONG_S, 1800000000));       // given without a clock
}

static void test_cookies(void)
{
    char out[200];
    CHECK(session_cookie(out, sizeof out, "abc", false));
    CHECK(!strcmp(out, "unsure_hub=abc; Path=/; HttpOnly; SameSite=Lax"));
    CHECK(session_cookie(out, sizeof out, "abc", true));
    CHECK(!strcmp(out, "unsure_hub=abc; Path=/; HttpOnly; SameSite=Lax; Max-Age=7776000"));
    CHECK(session_cookie(out, sizeof out, "", false));
    CHECK(!strcmp(out, "unsure_hub=; Path=/; HttpOnly; SameSite=Lax; Max-Age=0"));
    CHECK(!session_cookie(out, 20, "abc", false));
}

int main(void)
{
    for (int i = 0; i < SESSION_MAC_LEN; i++) mac[i] = (uint8_t)(i * 37 + 1);
    test_a_token_comes_back();
    test_anything_else_is_refused();
    test_it_ends();
    test_cookies();
    printf("all session tests passed\n");
}
