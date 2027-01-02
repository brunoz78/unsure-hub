# Unsure Hub — MQTT / Home Assistant

The hub publishes the state of the cat flap through MQTT and creates the Home Assistant entities with MQTT Discovery, in a **SureFlap Cat Flap** (in German: **SureFlap Katzenklappe**) device and one device per pet. No Home Assistant token or YAML is needed.

Everything below is relative to the topic prefix, `sureflap` by default (**Topic prefix** on the configuration page).

## Contents

1. [Topics](#topics)
2. [State messages](#state-messages)
3. [Events and debug](#events-and-debug)
4. [Home Assistant entities](#home-assistant-entities)
5. [Lock mode commands](#lock-mode-commands)
6. [Pet commands](#pet-commands)

## Topics

| Topic | Direction | Content |
|---|---|---|
| `<prefix>/status` | published, retained | `online` / `offline` (also the MQTT last will) |
| `<prefix>/lock_mode/state`, `…/attrs` | published, retained | lock mode of the flap |
| `<prefix>/curfew/state`, `…/attrs` | published, retained | curfew |
| `<prefix>/curfew/window/<n>` | published, retained | curfew window `<n>` = 1–4 of the hub, `HH:MM-HH:MM`, empty when not used |
| `<prefix>/battery/state`, `…/attrs` | published, retained | battery of the flap |
| `<prefix>/battery_level/state` | published, retained | the same in %, for the battery type set on the configuration page |
| `<prefix>/signal/state` | published, retained | how strongly the hub receives the flap, in dBm |
| `<prefix>/wifi_signal/state`, `…/attrs` | published, retained | how strongly the hub receives its Wi-Fi, in dBm; `channel` as attribute |
| `<prefix>/last_event/state`, `…/attrs` | published, retained | last passage |
| `<prefix>/pet/<slot>/state`, `…/attrs` | published, retained | location of a pet, `<slot>` = 1–8 |
| `<prefix>/pet/<slot>/name` | published, retained | name of a pet |
| `<prefix>/pet/<slot>/access` | published, retained | what a pet may do, see [pet access](#pet-access) |
| `<prefix>/pet/<slot>/indoor` | published, retained | `Indoor only` or `Unlocked`, for the switch: as asked for until the flap confirms it |
| `<prefix>/pet/<slot>/access/available` | published, retained | `online` while that access can be set |
| `<prefix>/event` | published, not retained | each passage of a pet |
| `<prefix>/passage` | published, not retained | each record of a long report |
| `<prefix>/command_failed` | published, not retained | a lock or access command, or a writing of the curfew times, that failed |
| `<prefix>/debug` | published, not retained | messages of the protocol decoding, as text |
| `<prefix>/lock_mode/set` | command | set the lock mode |
| `<prefix>/time/set` | command | `PRESS` sets the time of the flap (UTC, no offset), for a flap using records |
| `<prefix>/chips/read` | command | `PRESS` reads the chips of the flap, for a flap using records |
| `<prefix>/curfew/window/<n>/set` | command | set curfew window `<n>` = 1–4, same text (the others may be empty) |
| `<prefix>/pet/<slot>/location/set` | command | set the location of a pet |
| `<prefix>/pet/<slot>/name/set` | command | rename a pet |
| `<prefix>/pet/<slot>/access/set` | command | set what a pet may do |

Retained commands are ignored, so that an old message never changes the lock long after it was sent.

The hub publishes the discovery messages and the states when it connects to the broker, and again when Home Assistant announces `online` on `<discovery prefix>/status`. The states are also republished every 5 minutes.

## State messages

Each `state` topic holds a plain value, and the matching `attrs` topic a JSON object. Except for the lock mode, a value is only published once the hub knows it.

| Topic | State | Main attributes |
|---|---|---|
| `lock_mode` | `Unlocked`, `Keep In`, `Keep Out`, `Locked` or `Curfew` (`Unknown` before the first report) | `command_status`, `curfew_schedule`, `command_key_ready` and `flap_mode` (flaps using records) |
| `curfew` | `locked` / `open` | `lock_time`, `unlock_time`, `until` or `locks_at` (neither without a curfew, for a flap using records), `flap_curfew_state`, `detail` |
| `battery` | voltage in V | `battery_pct`, `updated`, and `adc`, `flap_clock` (register-based flaps) |
| `last_event` | text such as `Luna in · 18:22` | `pet`, `slot`, `direction`, `flap_time`, `inferred`, `time` |
| `pet/<slot>` | `inside` / `outside` | `slot`, `since`, `inferred` |

## Events and debug

`<prefix>/event` is sent for every passage of a pet, with the fields of the last event; `slot` is `0` and `pet` is `unknown` when the hub cannot tell which one:

```json
{"pet":"Luna","slot":1,"direction":"in","flap_time":"18:22","inferred":false,"time":"18:22:47"}
```

`direction` is `in`, `out`, `tried to go out` or `looked in`. A flap [using records](README.en.md#command-key) also reports a pet which it read and which stayed where it was: `did not go out` when read inside, `did not come in` when read outside, `did not go through` for a reading the hub cannot place.

`<prefix>/passage` follows the list of the status page, for the flaps sending [long reports](README.en.md#passages): every line is published, whether its chip is that of a pet or not. A record known to have no chip is not:

```json
{"id":12,"time":"18:22:47","record":1,"chip":"0123456789ab","code":"d15d","slot":1,"pet":"Luna","direction":"in","chip_number":"250268500000001"}
```

`slot` is `0`, and `pet`, `direction` or `chip_number` are `null`, while they are unknown. `direction` takes the values of the events, read with the [command key](README.en.md#command-key) or the calibration of the status page. The first passage after a pairing is published before the chip can be read. Filter on `pet` and `direction` in your automations.

`<prefix>/command_failed` gives the `target` (a lock mode, a pet and its access, or `curfew times`), the `reason`, the `actual_lock_mode` and the `time`.

`<prefix>/debug` repeats the messages of the protocol decoding, which the hub also prints on the USB serial console.

## Home Assistant entities

| Entity | Role |
|---|---|
| `select.catflap_lock_mode` | sets the lock mode |
| `sensor.catflap_lock_mode` | lock mode reported by the flap |
| `sensor.catflap_curfew` | curfew state |
| `text.catflap_curfew_window_1` … `_4` | the four curfew windows of the hub, `HH:MM-HH:MM` (the last three may be empty, and the first one too with a flap using records); several windows are for a flap using records |
| `button.catflap_set_time`, `button.catflap_read_chips` | set the time of the flap, read its chips ([flap using records](README.en.md#flap-chips)) |
| `sensor.catflap_battery` | battery voltage |
| `sensor.catflap_battery_level` | battery in % |
| `sensor.catflap_signal` | signal of the flap at the hub, in dBm |
| `sensor.catflap_wifi_signal` | Wi-Fi signal at the hub, in dBm |
| `sensor.catflap_last_event` | last passage |

**Pets** each have a device named after them, connected through the flap. They are numbered 1 to 8 (the chip slot of a register-based flap), so renaming one keeps its device, entities and history:

| Entity | Role |
|---|---|
| `sensor.catflap_pet_1` | location (`inside` / `outside`), shown under the pet name |
| `text.catflap_pet_1_name` | the pet name (device page of the pet, *Configuration* section) |
| `select.catflap_pet_1_location` | sets the location to `inside` or `outside` |
| `select.catflap_pet_1_access` | [pet access](#pet-access), for a flap using records |
| `switch.catflap_pet_1_indoor` | *Indoor only*: on sets that access to `Indoor only`, off to `Unlocked` |

The names and the states of the entities are in German or in English: **Language in Home Assistant** in the settings of the hub, German until it is changed. In English, the states are those of the topics. In German, the discovery messages carry templates translating them (`src/ha_text.c`), and automations must use the German states. The entity IDs, the topics and the payloads stay English in both.

| Entity | Topic, and Home Assistant in English | Home Assistant in German |
|---|---|---|
| lock mode | `Unlocked`, `Keep In`, `Keep Out`, `Locked`, `Curfew`, `Unknown` | `Entsperrt`, `Katzen eingesperrt`, `Katzen ausgesperrt`, `Beidseitig gesperrt`, `Ausgangssperre`, `Unbekannt` |
| pet access | `Unlocked`, `Indoor only`, `Keep Out`, `Locked` | `Frei`, `Nur Wohnung`, `Nur hinaus`, `Gesperrt` |
| location | `inside`, `outside` | `Drinnen`, `Draussen` |
| curfew | `locked`, `open` | `Gesperrt`, `Offen` |
| last event | `Luna in · 18:22` | `Luna kam herein · 18:22` |

An example dashboard section and optional automations are in [`homeassistant/`](homeassistant/README.md).

## Lock mode commands

Publish `Unlocked`, `Keep In`, `Keep Out`, `Locked` or `Curfew` to `<prefix>/lock_mode/set`, or use `select.catflap_lock_mode`. Commands are refused until the hub has [verified the session key](README.en.md#flap-clock), and in [listening mode](README.en.md#listening); a refused or unanswered command is reported on `<prefix>/command_failed`.

With a flap [using records](README.en.md#command-key), commands need the command key of the flap's session, and the state changes when the flap confirms them. `Curfew` is [applied by the hub](README.en.md#command-key): the lock mode then reads `Curfew`, and its `flap_mode` attribute gives the mode the flap is in. Any other mode ends it. `Locked` keeps the pets outside from coming in.

<a id="pet-access"></a>

## Pet access

With such a flap, each pet gets a list with `Unlocked`, `Indoor only`, `Keep Out` and `Locked`, unavailable until the flap has told where it keeps its chip, which the hub [reads when the flap connects](README.en.md#flap-chips). Publish one of these to `<prefix>/pet/<slot>/access/set`, or use `select.catflap_pet_<slot>_access`. The state changes when the flap confirms, and a failure is reported on `<prefix>/command_failed`, with the pet and the access as target, such as `<name> Indoor only`. One command is sent at a time: another one, for a pet or the lock mode, waits for up to two minutes until the flap has answered, the lock mode first, and only the latest wish for each is kept. A command the flap does not acknowledge is reported about ten seconds after its last sending.

> [!WARNING]
> `Keep Out` lets the pet go out and keeps it from coming back in, and `Locked` keeps it from going through either way: mind where the pet is, as it may be shut outside.

## Pet commands

<a id="positions"></a>**Positions:** when a pet used another door, set its position with **Inside** / **Outside** on the status page, with its `select` entity, or by publishing `inside` or `outside`, not retained, to `<prefix>/pet/<slot>/location/set`:

```yaml
action: mqtt.publish
data:
  topic: sureflap/pet/1/location/set
  payload: inside
```

**Names:** type them on the status page, edit the text entity, or publish the name to `<prefix>/pet/<slot>/name/set`. The hub saves it and updates the entity names, the last event and the web page. A pet the flap reports without a name appears as `Pet <slot>`, ready to be named. An empty name forgets the pet, with its chip and location, and removes its entities; its chip is then ignored, so that reading the flap does not add it again. A name you override in the Home Assistant entity settings takes precedence over the hub's.
