#include "session.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

void session_format(char token[SESSION_TOKEN], int64_t expiry, const uint8_t mac[SESSION_MAC_LEN])
{
    size_t at = (size_t)snprintf(token, SESSION_TOKEN, "%016" PRIx64 ".", (uint64_t)expiry);
    for (int i = 0; i < SESSION_MAC_LEN; i++) at += (size_t)snprintf(token + at, SESSION_TOKEN - at, "%02x", mac[i]);
}

static int digit(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

bool session_parse(const char *token, int64_t *expiry, uint8_t mac[SESSION_MAC_LEN])
{
    if (strlen(token) != SESSION_TOKEN - 1 || token[16] != '.') return false;
    uint64_t time = 0;
    for (int i = 0; i < 16; i++) {
        int d = digit(token[i]);
        if (d < 0) return false;
        time = time << 4 | (uint64_t)d;
    }
    if (time > INT64_MAX) return false;
    for (int i = 0; i < SESSION_MAC_LEN; i++) {
        int high = digit(token[17 + 2 * i]), low = digit(token[18 + 2 * i]);
        if (high < 0 || low < 0) return false;
        mac[i] = (uint8_t)(high << 4 | low);
    }
    *expiry = (int64_t)time;
    return true;
}

bool session_fresh(int64_t expiry, int64_t now)
{
    return now < expiry;
}

bool session_cookie(char *out, size_t size, const char *token, bool remember)
{
    char age[24] = "";
    if (!token[0]) snprintf(age, sizeof age, "; Max-Age=0");
    else if (remember) snprintf(age, sizeof age, "; Max-Age=%d", SESSION_LONG_S);
    int n = snprintf(out, size, SESSION_COOKIE "=%s; Path=/; HttpOnly; SameSite=Lax%s", token, age);
    return n > 0 && (size_t)n < size;
}
