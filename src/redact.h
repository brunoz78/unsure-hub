// Keeps the key of the flap out of the log. A key frame (type 0x0e) is the key itself but for a
// public mask. The enciphered frames stay whole: app.js cuts them in a log saved to be shared.
//
// Plain C without any ESP-IDF dependency, so it is also unit tested on the host
// (test/test_redact.c).
#pragma once

// Hides the key in the hex text of a whole frame, in place: any other frame stays as it is.
void redact_key_frame(char *hex);

