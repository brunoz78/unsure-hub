// The German texts of the Home Assistant entities. The topics keep the English names of flap.c:
// the discovery messages carry templates, with which Home Assistant translates the states it
// shows and the options it sends.
#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    HA_TEXT_LOCK,           // flap_lock_name
    HA_TEXT_ACCESS,         // flap_access_name
    HA_TEXT_LOCATION,       // flap_location_name
    HA_TEXT_CURFEW,         // the state of the curfew: locked, open
    HA_TEXT_DIRECTION,      // flap_dir_name, within the text of the last event
    HA_TEXT_COUNT
} ha_text_t;

#define HA_TEMPLATE_LEN 640

// The German text of an English one, itself without a translation.
const char *ha_text(ha_text_t map, const char *english);

// The template showing a state, and the one turning an option back into the English command.
// False if it does not fit.
bool ha_state_template(ha_text_t map, char *out, size_t len);
bool ha_command_template(ha_text_t map, char *out, size_t len);

// The template translating the text of the last event ("Luna in · 18:22").
bool ha_event_template(char *out, size_t len);
