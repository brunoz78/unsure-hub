// The sign-in to the web pages: a token the browser keeps as a cookie, "<expiry>.<MAC>" in hex.
// The MAC is over the expiry and the password, with a secret of the hub (web_ui.c): nothing is
// stored per browser, a restart keeps everybody signed in, and a new password signs all out.
//
// Plain C without any ESP-IDF dependency, so it is also unit tested on the host
// (test/test_session.c).
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SESSION_COOKIE    "unsure_hub"
#define SESSION_MAC_LEN   32
#define SESSION_TOKEN     (16 + 1 + 2 * SESSION_MAC_LEN + 1)    // with its terminator
#define SESSION_SHORT_S   (24 * 3600)           // the browser forgets it when closed
#define SESSION_LONG_S    (90 * 24 * 3600)      // "stay signed in"

void session_format(char token[SESSION_TOKEN], int64_t expiry, const uint8_t mac[SESSION_MAC_LEN]);
// False unless the token has exactly the form session_format gives. Says nothing of the MAC.
bool session_parse(const char *token, int64_t *expiry, uint8_t mac[SESSION_MAC_LEN]);
// Before the clock is set, now is near 0: a token from before a restart is still taken, and one
// given then ends once the clock is set.
bool session_fresh(int64_t expiry, int64_t now);
// The Set-Cookie header: kept for SESSION_LONG_S if remember, else until the browser closes. An
// empty token deletes the cookie. Returns false if it does not fit.
bool session_cookie(char *out, size_t size, const char *token, bool remember);
