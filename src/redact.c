#include "redact.h"

#include <string.h>

void redact_key_frame(char *hex)
{
    if (strncmp(hex, "0e", 2)) return;
    for (size_t i = 4, n = strlen(hex); i < n; i++) hex[i] = '*';
}

