// Keeps the key of the flap out of what the status page shows, and out of a log shared in a bug
// report. A key frame (type 0x0e) is the key itself but for a public mask. An enciphered frame
// (type 0x01) gives the keystream wherever its content is known too, and the log often tells it
// in the line beside.
//
// Plain C without any ESP-IDF dependency, so it is also unit tested on the host
// (test/test_redact.c).
#pragma once

#include <stddef.h>

// Hides the key in the hex text of a whole frame, in place: any other frame stays as it is.
void redact_key_frame(char *hex);

// Cuts the enciphered part of a frame out of a log line "<tag> <hex>", in place: its type, number
// and session stay, then how long it was. Any other line stays as it is. Returns whether it cut.
int redact_log_line(char *line, size_t size);
