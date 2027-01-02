#include "redact.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define HEAD      8     // digits of a frame in the clear: type, number, session
#define SHORTEST  24    // digits of the shortest enciphered frame (a write to a register)

void redact_key_frame(char *hex)
{
    if (strncmp(hex, "0e", 2)) return;
    for (size_t i = 4, n = strlen(hex); i < n; i++) hex[i] = '*';
}

int redact_log_line(char *line, size_t size)
{
    char *hex = strchr(line, ' ');
    if (!hex || strncmp(++hex, "01", 2)) return 0;
    size_t n = strlen(hex);
    if (n < SHORTEST) return 0;
    for (size_t i = 0; i < n; i++) {
        if (!isxdigit((unsigned char)hex[i])) return 0;
    }
    snprintf(hex + HEAD, size - (size_t)(hex + HEAD - line), "… (%u bytes)", (unsigned)(n / 2));
    return 1;
}
