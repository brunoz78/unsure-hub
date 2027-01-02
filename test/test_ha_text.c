// Every state the hub sends to Home Assistant has a German text, and every option leads back to
// its command.
#include <stdio.h>
#include <string.h>
#include "flap.h"
#include "ha_text.h"

static int failed;

static void check(bool ok, const char *what, const char *text)
{
    if (ok) return;
    printf("FAIL %s: %s\n", what, text);
    failed++;
}

static void translated(ha_text_t map, const char *english)
{
    check(strcmp(ha_text(map, english), english) != 0, "no translation", english);
    check(!strchr(ha_text(map, english), '\''), "a quote would end the text in the template", english);
}

static void distinct(ha_text_t map, const char *(*name)(int), int count)
{
    for (int a = 0; a < count; a++) {
        for (int b = 0; b < a; b++) {
            check(strcmp(ha_text(map, name(a)), ha_text(map, name(b))) != 0, "two options read the same", name(a));
        }
    }
}

int main(int argc, char **argv)
{
    char text[HA_TEMPLATE_LEN];
    if (argc > 1) {     // the templates, to try them in Home Assistant
        for (int map = 0; map < HA_TEXT_DIRECTION; map++) {
            if (ha_state_template((ha_text_t)map, text, sizeof text)) printf("%s\n", text);
            if (ha_command_template((ha_text_t)map, text, sizeof text)) printf("%s\n", text);
        }
        if (ha_event_template(text, sizeof text)) printf("%s\n", text);
        return argv[1][0] == 0;
    }
    for (int i = 0; i < FLAP_LOCK_COUNT; i++) translated(HA_TEXT_LOCK, flap_lock_name(i));
    translated(HA_TEXT_LOCK, flap_lock_name(-1));
    for (int i = 0; i < FLAP_ACCESS_COUNT; i++) translated(HA_TEXT_ACCESS, flap_access_name(i));
    translated(HA_TEXT_LOCATION, flap_location_name(FLAP_LOC_INSIDE));
    translated(HA_TEXT_LOCATION, flap_location_name(FLAP_LOC_OUTSIDE));
    translated(HA_TEXT_CURFEW, "locked");
    translated(HA_TEXT_CURFEW, "open");
    for (int i = FLAP_DIR_IN; i <= FLAP_DIR_STAYED_OUT; i++) translated(HA_TEXT_DIRECTION, flap_dir_name(i));
    translated(HA_TEXT_DIRECTION, "came in");       // an event without a pet
    translated(HA_TEXT_DIRECTION, "went out");
    distinct(HA_TEXT_LOCK, flap_lock_name, FLAP_LOCK_COUNT);
    distinct(HA_TEXT_ACCESS, flap_access_name, FLAP_ACCESS_COUNT);
    // the names of the web page (data/app.js)
    static const char *const LOCKS[][2] = { { "Unlocked", "Entsperrt" }, { "Keep In", "Katzen eingesperrt" },
        { "Keep Out", "Katzen ausgesperrt" }, { "Locked", "Beidseitig gesperrt" } };
    for (int i = 0; i < 4; i++) check(!strcmp(ha_text(HA_TEXT_LOCK, LOCKS[i][0]), LOCKS[i][1]), "not as on the page", LOCKS[i][0]);
    check(!strcmp(ha_text(HA_TEXT_ACCESS, "Indoor only"), "Nur Wohnung"), "not as on the page", "Indoor only");

    check(!strcmp(ha_text(HA_TEXT_LOCK, "other"), "other"), "an unknown text changes", "other");

    check(ha_state_template(HA_TEXT_CURFEW, text, sizeof text), "template", "does not fit");
    check(!strcmp(text, "{{ {'locked':'Gesperrt','open':'Offen'}.get(value, value) }}"), "state template", text);
    check(ha_command_template(HA_TEXT_CURFEW, text, sizeof text), "template", "does not fit");
    check(!strcmp(text, "{{ {'Gesperrt':'locked','Offen':'open'}.get(value, value) }}"), "command template", text);
    for (int map = 0; map < HA_TEXT_COUNT; map++) {
        check(ha_state_template((ha_text_t)map, text, sizeof text), "template", "does not fit");
        check(ha_command_template((ha_text_t)map, text, sizeof text), "template", "does not fit");
    }
    check(ha_event_template(text, sizeof text), "template", "does not fit");
    // the names of the entities
    static const char *const NAMES[] = { "Location", "Access", "Indoor only", "Curfew", "Curfew window", "Last event",
        "Lock state", "Lock", "Battery voltage", "Battery", "Signal strength", "Wi-Fi signal of the hub", "Set the clock",
        "Read the chips", "SureFlap Cat Flap", "Cat", "Pets kept in: they can come in, but not go out",
        "No curfew", "Pets can go in and out" };
    for (size_t i = 0; i < sizeof NAMES / sizeof NAMES[0]; i++) {
        check(strcmp(ha_name(NAMES[i]), NAMES[i]) != 0, "no German name", NAMES[i]);
    }
    check(!strcmp(ha_name("Access"), "Recht"), "German name", ha_name("Access"));
    check(!strcmp(ha_name("Signal strength"), "Signalstärke"), "German name", ha_name("Signal strength"));

    // in English the states of the topics are shown as they are: no template at all
    ha_text_english(true);
    check(!strcmp(ha_text(HA_TEXT_LOCK, "Keep In"), "Keep In"), "English option", ha_text(HA_TEXT_LOCK, "Keep In"));
    check(!strcmp(ha_name("Access"), "Access"), "English name", ha_name("Access"));
    for (int map = 0; map < HA_TEXT_COUNT; map++) {
        check(!ha_state_template((ha_text_t)map, text, sizeof text), "template", "in English");
        check(!ha_command_template((ha_text_t)map, text, sizeof text), "template", "in English");
    }
    check(!ha_event_template(text, sizeof text), "event template", "in English");
    ha_text_english(false);
    check(!strcmp(ha_text(HA_TEXT_LOCK, "Keep In"), "Katzen eingesperrt"), "German again", "Keep In");

    char tiny[20];
    check(!ha_state_template(HA_TEXT_LOCK, tiny, sizeof tiny), "a cut template", "is taken");
    check(!ha_event_template(tiny, sizeof tiny), "a cut template", "is taken");
    if (!failed) printf("All Home Assistant text tests passed\n");
    return failed != 0;
}
