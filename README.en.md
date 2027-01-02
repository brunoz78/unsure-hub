# Unsure Hub — local ESP32-C5 hub for SureFlap Cat Flap Connect

[Deutsch](README.md) | **English**

> [!NOTE]
> This is a fork of [kayl669/unsure-hub](https://github.com/kayl669/unsure-hub), with the web interface in German and English (**DE** / **EN** at the top of the page) and the texts in Home Assistant in either language. The [German README](README.md) is the main one. [What was tested](#tests) with this fork was on a DFRobot FireBeetle 2 ESP32-C5 (DFR1222) bought from [Bastelgarage](https://www.bastelgarage.ch/firebeetle-2-esp32-c5-iot-development-board).

A **$7, 100% local replacement for the SureFlap / Sure Petcare Connect Hub** built on an **ESP32-C5** (dual-band 5 GHz Wi-Fi + IEEE 802.15.4) that talks directly to **Home Assistant** over MQTT.

No cloud account, no official SureFlap Hub, no companion server, no TLS hacks, and no subscriptions — just direct 802.15.4 / MiWi communication between your ESP32-C5 and your SureFlap Microchip Cat Flap Connect (Pet Door Connect untested).

```
┌──────────────────────┐   802.15.4 Ch 15 (PAN 0x3421)   ┌────────────────────┐   MQTT Discovery (5 GHz Wi-Fi)   ┌────────────────┐
│ SureFlap Pet Door /  │ ◄─────────────────────────────► │   ESP32-C5 Board   │ ◄──────────────────────────────► │ Home Assistant │
│ Cat Flap Connect     │   check-ins + 0x09 cmd window   │  (ESP-IDF v5.5+)   │        (your MQTT broker)        │  Dashboard     │
└──────────────────────┘                                 └────────────────────┘                                  └────────────────┘
```

## Contents

- [Web interface](#web-interface)
- [Features](#features)
- [Hardware](#hardware-required--compatibility)
- [What was tested](#tests)
- [Installation](#installation)
- [Home Assistant and MQTT](#home-assistant-and-mqtt)
- [Wireless updates](#wireless-updates-ota)
- [Flap clock](#flap-clock)
- [Curfew](#curfew)
- [Troubleshooting](#troubleshooting)
- [Returning to the official hub](#returning-to-the-official-sureflap-hub)
- [Protocol documentation](#protocol-documentation)
- [Development](#development)
- [Project layout](#project-layout)

## Web interface

The hub serves its own web page, in English and German. The names, chip numbers, times and network details in the pictures are made up.

<p align="center">
  <img src="docs/images/status-en.png" width="620" alt="Overview with the lock, pets, curfew, battery, flap signal, Wi-Fi signal and passages">
</p>

The top tells whether the flap and MQTT are connected. Once the hub has not heard the flap for 30 seconds, it reads **Flap not connected**.

The menu on the left holds the **Overview**, **Manage pets**, **Settings**, **Diagnostics** and the restart, along with the language, the look and the version. On a phone, the button at the top left opens it.

**Pets** tells for each pet whether it is inside or outside; if that is wrong, tap it here to correct it. With the switch **Indoor only** the pet comes in but no longer goes out. **Curfew** holds the four [time windows](#curfew), **Passages** lists who used the flap and when.

<p align="center">
  <img src="docs/images/phone-en.png" width="260" alt="Status page on a phone, light theme">
  &nbsp;
  <img src="docs/images/phone-dark-en.png" width="260" alt="Status page on a phone, dark theme">
</p>

The look follows the device or is chosen in the menu: **Light**, **Dark**, **Vivid** or **Auto**. Each browser keeps its choice. The page asks before the hub keeps the pets in or out or locks the flap both ways. A change is shown as on its way until the flap has confirmed it.

Settings for the Wi-Fi, MQTT, the flap and the clock:

<p align="center">
  <img src="docs/images/config-en.png" width="620" alt="Settings for the Wi-Fi and MQTT">
</p>

## Features

* **Full two-way local control:** Set lock mode (**Unlocked**, **Keep In**, **Keep Out**, **Locked**) directly from Home Assistant.
* **Native Home Assistant MQTT Auto-Discovery:** a **SureFlap Cat Flap** device with the battery, the signal strength and the lock-mode `select`, and a device per pet with its location, the list correcting it and, for flaps using records, the switch **Indoor only** — no HA token or YAML needed.
* **[Curfew](#curfew) in the flap:** four time windows, each with a switch of its own, stored in the flap itself.
* **Automatic clock sync (register-based flaps):** the hub keeps the flap clock on NTP time.
* **Real-time pet tracking & telemetry:** per-pet inside/outside state (with an optional toggle mode for Pet Door Connect units that send `0x61` for both entries and normal-speed exits), `0x40` peek (`looked in`) decoding, last event, signal strength of the flap, battery voltage/percentage (the percentage follows the cells chosen on the configuration page: alkaline, or 4 or 5 NiMH rechargeables), and flap clock.
* **Pet passages from long reports:** [pets recognised by their chip number](#passages), with the direction read with the [command key](#command-key), or told once on the status page.
* **Auto-learning session keystream:** the hub recovers the flap's per-session XOR keystream on pair/re-pair and verifies it against NTP time before writing any register.
* **Wi-Fi and 802.15.4 on one chip:** the ESP32-C5 has a single radio, shared through the ESP-IDF coexistence arbitration with Wi-Fi modem sleep. The hub connects over 5 GHz only.
* **Takes over from a previous hub:** with the radio address of that hub, the flap keeps talking to "its" hub, without a new pairing. With any other address (the one the ESP32 builds from its own MAC by default), the flap pairs again with its button, or when its batteries are put back.
* **Status LED:** on the on-board RGB LED, green while the flap is connected (purple while it is connected and a pet is outside, green again once every pet with a known location is inside), blinking orange while the hub waits for it, blue in [listening mode](#listening), blinking red without Wi-Fi.
* **Listening mode:** from the status page, the hub stays silent and [logs the exchanges of the flap with another hub](#listening).
* **Flaps using records:** with a key [assigned or worked out by the hub, or learnt in listening mode](#command-key), set the lock modes and what each pet may do, from Home Assistant or the web pages, and follow the pets going in and out, with the battery of the flap. The hub [reads the chips of the flap](#flap-chips) when it connects.
* **Web interface and wireless updates:** status page with a radio debug log, configuration page and ArduinoOTA-compatible updates. The pages are in German and English, switched in the menu (each browser keeps its choice). The Home Assistant entities are in German or [in English](#ha-language), a setting of the hub; the API, the MQTT topics and the log stay in English.

---

## Hardware Required & Compatibility

* Any **ESP32-C5** dev board with 4 MB+ flash (e.g., ESP32-C5-DevKitC-1, ~$7) — chosen because it combines **5 GHz Wi-Fi** and **IEEE 802.15.4** on a single chip. **Tested on:** DFRobot **FireBeetle 2 ESP32-C5** (DFR1222). The status LED drives the WS2812 LED on GPIO27 of the Waveshare ESP32-C5-MINI-KIT and of the ESP32-C5-DevKitC-1; on another board, change `HUB_LED_GPIO` in `src/status_led.h` (`-1` disables it).
* **Flap tested:** **SureFlap Microchip Cat Flap Connect**, both with register-based firmware and with a firmware [using records](#command-key). Leave the physical rotary dial in **Position 1 / Unlocked** so the motorized lock pins respond to wireless commands.
* **Untested (may require register/direction adjustments):** SureFlap Microchip Pet Door Connect (DualScan), Microchip Pet Feeder Connect, and Felaqua Connect.
* An MQTT broker (e.g. the Mosquitto add-on of Home Assistant) and NTP access from your network.

<a id="tests"></a>

### What was tested

Checked from 2026-12-30 on with the FireBeetle 2 ESP32-C5 and a flap using records (type plate `IDSCF`, firmware `335.422` in the Sure Petcare app), without an official hub:

| Function | Result |
| --- | --- |
| Pairing the flap with the hub's own address | works |
| Working out the [command key](#command-key) without an official hub | works |
| Key after a change of batteries | After four changes the flap always came back with the same session, and the kept key was still valid, also after the hub and the flap lost power together. |
| Resetting the flap (holding its gear button for about 10 seconds) | deletes the pets and the curfew times in the flap; the session and the key were kept |
| Teaching the pets again afterwards | works, the hub recognises them and shows them as learned |
| Clock of the flap after a change of batteries | set again automatically |
| **Unlocked** and **Locked** | confirmed with a pet at the flap |
| Key for commands, assigned by the hub by itself | confirmed after **Search the key again** (2027-01-02); not yet checked with a flap the hub has never seen |
| Reading the chips, recognising pets | works, also if the pet does not go through |
| Home Assistant over MQTT | display, and switching to **Locked** and **Unlocked**, confirmed |
| Signal strength of the flap, on the status page and in Home Assistant | works |
| Passages in and out | works (2026-12-31) |
| **Indoor only** for a single pet | checked at the flap with the chip of a cat (2027-01-01) |
| **Keep In**, **Keep Out**, the other access settings of single pets | acknowledged by the flap (2026-12-31), the effect on a pet not checked yet |
| Curfew | reading the times and storing them in the flap confirmed, and checked on one flap with a short window that it locks at the time set (2027-01-01, [more](#curfew)) |

> [!WARNING]
> **Pet Safety & Disclaimer:** This is an independent, reverse-engineered open-source project and is **not affiliated with, endorsed by, or connected to Sure Petcare / SureFlap** (all product names and trademarks belong to their respective owners). Software bugs, RF interference, or power loss could cause a flap to lock a pet inside or outside unexpectedly. Always verify lock behavior thoroughly before relying on it, check the [curfew](#curfew) at your flap too, and never rely on this project as the sole safeguard for your pet's welfare.

---

## Installation

### 1. Flash the ESP32-C5 over USB

You need the board, a USB data cable (not one for charging only) and a computer with [Python](https://www.python.org/).

1. Download [`sureflap_hub_merged.bin`](https://github.com/brunoz78/unsure-hub/releases/latest/download/sureflap_hub_merged.bin) of the [latest release](https://github.com/brunoz78/unsure-hub/releases/latest).
2. Connect the board over USB.
3. Run this in the folder of the file (with your own port instead of `COM3`):

   ```bash
   python -m pip install esptool
   python -m esptool --chip esp32c5 --port COM3 write-flash 0x0 sureflap_hub_merged.bin
   ```

The file holds the firmware and the web pages. It **erases existing settings**, so [update over Wi-Fi](#wireless-updates-ota) a hub already set up. To build the firmware yourself, see [Development](#build).

### 2. Configure the Hub

1. Join the open Wi-Fi network **`SureFlap-hub`** (2.4 GHz). A captive portal should open the configuration page; otherwise open **`http://192.168.4.1/`**.
2. Fill in Wi-Fi (a 5 GHz network), country code, MQTT server and credentials, time zone and an **OTA password**, then save. The pets are named under **Manage pets**, once the flap has told about them.

Afterwards the hub's page is at **`http://unsure-hub.local/`** (or its IP address): live status, **Configuration** (`/config`) and restart. Every page needs a sign-in with the OTA password. It lasts until the browser is closed, a day at most, or 90 days with **Stay signed in**. **Sign out** is in the menu, and a new OTA password signs all devices out. Without a sign-in only the version can be read, at `/api/version`. Settings are stored in NVS flash and survive updates.

* **Time zone:** a POSIX TZ string (default `CET-1CEST,M3.5.0,M10.5.0/3`, central Europe; UK: `GMT0BST,M3.5.0/1,M10.5.0`). It must match the flap clock. A flap previously connected to an official hub keeps its clock in UTC: use `UTC0` (times and curfew are then in UTC).

### 3. Connect the Cat Flap

Open the **Log** under **Diagnostics** to follow the connection. The radio starts about 10 seconds after the Wi-Fi connection (`started 802.15.4 on ch 15 PAN 0x3421`), then:

| Line | Meaning |
|---|---|
| `beaconreq` | the flap is looking for a hub |
| `assoc`, then `start` | it is joining |
| `online`, every few seconds | it is connected |
| `data` | it sends reports; **Flap session** appears on the status page |

Lock commands stay refused until the hub has verified the session key against the flap clock across an even and an odd hour. [Automatic clock synchronisation](#flap-clock) starts a few hours later. A flap [using records](#command-key) needs its command key instead.

<a id="take-over"></a>

#### Take over from a previous hub

This is the method tested with a flap previously connected to an official hub. The ESP32 uses the radio address of that hub, so once the address is set, **the two must never be powered at the same time**, unless the ESP32 is [listening](#listening).

1. Under **Diagnostics**, press **Start listening**: the ESP32 logs the frames and answers none.
2. Plug in the previous hub and wait until the flap is connected to it (press the flap's settings button if needed).
3. The **Listening mode** card shows the flap and that hub with their addresses.
4. **Unplug the previous hub.**
5. Press **Use this address** at that hub: the address of this hub is now the one of the previous hub, kept across restarts (**Build it again** goes back to the one built from the MAC of the chip). There is no field for it on the configuration page.
6. Press **Stop listening**.
7. The flap looks for its hub by itself, in bursts about a minute apart.

#### Pair with the ESP32's own address

Unplug any other hub, then press the settings/cog button of the flap (or power-cycle its batteries if it isn't paired to another hub). This path has not been confirmed with the current replies: if it stops at `beaconreq`, use the take-over method.

Seen on a flap using records that was following the address of an official hub (2026-12-09), after **Build it again** gave the hub the address built from its own MAC, with the official hub unplugged and never plugged back:

* The flap did not follow by itself: its frames, sent to the old address, were dropped by the radio, and it sent nothing else for the 9 minutes watched.
* After the button of the flap was pressed, it sent `beaconreq`, `assoc` and `start` and went on checking in every 5 s.
* Its **session and the command key learnt earlier were kept**: the hub did not send the `0e` message then with which the official hub opens a session. The memory of the flap was read with that key (the four chips, with their access), after the flap had repeated for a while a record of its lock mode instead of answering, which the log shows as `answer not understood`; the first reading ended 30 minutes after, a second one at once.
* The button of the flap also starts its adding of a pet, which the hub reads as `a pet was added at the flap`.

So the key is tied to the session of the flap, not seen to depend on the radio address; but a new session (batteries, another hub opening one) needs another key, which the hub [works out again](#command-key) or learns in [listening mode](#listening). Going back to the address of the other hub, before the flap re-associates, makes it follow again with the same session.

<a id="listening"></a>

#### Listening mode

**Start listening**, under **Diagnostics**, turns the ESP32 into an observer of the flap and another hub, for instance to study what this firmware does not send yet.

* Nothing is sent, not even radio acknowledgements, so the other hub may use the same radio address.
* Every hub of the network is heard, whatever its radio address: the **Listening mode** card lists the addresses (up to 8, the flap included) with what each is, how many frames it sent and when the last one came. The list **Log of** limits the log to the frames of one hub and those of the flap addressed to it; listening again, or stopping it, shows them all.
* The debug log shows the frames of both as if they were the ESP32's own: those of the flap as received (`beaconreq`, `assoc`, `start`, `online`, `data`, `ack`, `txcmd-ack`, `resync`), those of the other hub as sent (`txbeacon`, `txassoc`, `txstart`, `txsleep`, `txwake`, `txack`, `txcmd`). `unknown` and `txunknown` are messages the firmware does not name; a frame whose sender cannot be told yet is logged whole, as `raw`.
* Check-ins and the replies sending the flap back to sleep are merged, with a count: only the latest of each is shown.
* The reports of the flap are decoded as usual, so [passages](#passages) are listed and Home Assistant keeps following the pets. Commands to the flap are refused.
* The ESP32 only holds the latest 30 lines. Keep the status page open: it keeps all those it receives, says when some were missed (a browser may slow down a hidden tab), and **Save the log** downloads them. **Clear the log** empties it, on the page and on the ESP32. **Save the log** cuts enciphered frames short, as the key of the flap can be worked out from whole ones: only share this file. **Save with whole frames** is for your own troubleshooting. A key assigned is never in the log. The **raw data** of another hub may contain the key, so do not publish them.
* The mode is kept across restarts and updates. The LED is blue.

Place the ESP32 where it hears both. It shares its radio with Wi-Fi, so a frame can be missed: repeat what you want to capture.

> [!IMPORTANT]
> Start listening **before** plugging in the other hub. If both use the same radio address, unplug the other hub before pressing **Stop listening**, erasing the settings or installing an older firmware, which ignores this mode.

<a id="command-key"></a>

#### Commands of a flap using records

Some flaps take their settings as [records](docs/PROTOCOL.md#records) which the keystream learnt from their reports does not cover. The hub gets the key for them in three ways.

**Assigned by the hub.** The hub does this by itself once the reports show that the flap uses records and it has no full key for its session. For a flap just paired this takes a status report and a passage: move the door once. The hub gives the flap a new key and uses it as soon as a report can be read with it; until then it sends the flap no commands. This is the fastest way, and the only one with which the [curfew](#curfew) shows up.

If the flap does not take the key, the hub tries twice more, about 10 minutes apart, then once a day. **Assign a new key** under **Diagnostics** does it by hand. In listening mode the hub assigns no key.

**Worked out by the hub.** If assigning fails, the hub works the key out from the flap's own reports, and logs its progress as `KEYSEARCH …` lines:

1. It listens: a status report and one passage (a pet, or the flap opening without a chip) give most of the key, and the check-ins give the flap's clock, whether it is the real time or restarted from 00:00.
2. Then it sends memory requests, one every other check-in (about 45 minutes at most, again if one gets lost), trying the 256 values of their checksum: the flap answers the right one, which gives the rest of the key but the memory record bytes.
3. It reads the flap's memory, acknowledging each record, which gives the last bytes. The log reads `Command key learnt for session …`.
4. It sets the flap's clock, and checks it in the next check-ins (the time of day comes out right; the date the flap keeps may not).

Requests, acknowledgements and the clock change no setting of the flap. A session number always has the same key, and a flap goes back to sessions it used before: the hub keeps the keys it learnt (32 sessions), checks the one of a session against its first report when the flap goes back to it, and uses it at once (it then only sets the clock), or learns the session again if three reports in a row do not fit. **Key search** on the status page shows how far it is.

**From another hub.** The hub also learns the key from changes made through another hub:

1. **Start listening**, then plug in the other hub and wait until the flap is connected to it.
2. In its app, change the lock mode, once or twice, ending with the one you want. The log reads `Command key learnt for session …`; wait for it after the **last** change, as another session may start at any time.
3. Unplug the other hub, then **Stop listening**.

**Command key** on the status page then reads `ready`. The status page and Home Assistant can then:

* set the lock modes **Unlocked**, **Keep In**, **Keep Out** and **Locked**. Locked keeps the pets outside from coming in; its value comes from [PetHubLocal](https://github.com/plambrechtsen/pethublocal);
* set what each pet may do: **Unlocked**, **Indoor only**, **Keep Out** or **Locked**, from its list in Home Assistant; the switch **Indoor only** in the overview sets the first two. Both are greyed out until the flap has told where it keeps the chip. **Keep Out** lets the pet go out and keeps it from coming back in; **Locked** keeps it from going through either way. Mind where the pet is when choosing one of them, as it may be shut outside.

The same key reads, in the reports of the flap, the direction of the [passages](#passages) and the battery voltage. The flap seldom gives the latter (once in one night observed); until it does, and without the key, the battery comes from the check-ins of the flap, which carry it unencrypted (byte 3, `V = 2.1075 + adc * 0.0225`), published when it moves or every 15 minutes.

<a id="flap-chips"></a>

**Chips of the flap.** The hub reads the memory of the flap by itself shortly after the flap connects: after a restart, after listening mode, or when the flap comes back after two minutes of silence. It also reads it as soon as the flap reports that a pet was added with its button. **Read the chips of the flap**, under **Manage pets**, reads it again at any time. **Remove from the flap**, on the card of a pet there, deletes its chip from the memory of the flap as the official hub does (the pet stays configured here, and is added to the flap again with its button); the value it writes was deduced from captures and confirmed on the flap: it reports the removal, and the pet is read again when it is added back with the button of the flap. **Set the time of the flap** sends the command the official hub sends after a change of time zone or curfew: UTC, no time zone. An **offset** field next to the button sends the time moved by that many minutes (to see whether the clock of the flap follows it; send 0 to put it right again). The status page also shows the time the flap writes in its latest report (UTC), read with the command key, to see whether it is right: the command was checked to set it, forwards and backwards.

* The flap sends its places one at a time: a reading takes a few minutes. A lock or access command goes first, and the reading starts again afterwards.
* The pets get the access the flap has for them, and their access lists can be used.
* A chip of no configured pet is **added as a new pet** (`Pet 5`, …) in a free slot, with its Home Assistant entities: name it under **Manage pets**. **Delete pet** deletes it there; it is added again at the next reading if its chip is still in the flap.
* A pet whose chip has left the flap stays in the hub. Each card under **Manage pets** tells whether the pet is **learned by the flap**; with **not learned**, the last reading did not find its chip.

Keep in mind:

* The key holds as long as the session of the flap: after its batteries are removed, a new pairing or another hub, the hub works it out again, or takes the one it kept if the flap goes back to an earlier session.
* This was worked out with one flap over one afternoon: check at the flap that a command did what you expect.

<a id="passages"></a>

#### Pets of a flap sending long reports

Some flaps report their passages in [long reports](docs/PROTOCOL.md#long-reports). The **Passages** section of the status page lists them, newest first.

1. Let the pets go through the flap. The hub finds how to read their chip numbers, and **Manage pets** offers each unknown chip with its number: type the name and press **Add this pet**. With the [command key](#command-key), a record without a chip, which follows most passages, tells it at once. Otherwise, to tell which key is right, the hub waits for the passages of two pets whose microchips start with the code of your country (the Wi-Fi country code) or of a manufacturer, or for several passages of one. With a single pet, both values come as often as each other: the record without a chip is then told by its direction bytes, which never change while the pet's do, so one passage each way is enough, and those bytes also give the direction of every passage, without telling it (step 2). The records without a chip, once recognised, are left out of the list.
2. With the [command key](#command-key) of the session, or once the record without a chip is recognised from its direction bytes (step 1), the hub reads the direction by itself. A pet which did not go through, such as one only looking through the flap, stays where it was, and the last event reads **did not go out** if the flap read it inside, **did not come in** if outside. Otherwise, on a line matching a passage you saw, choose what the pet did and press **Set**: **It went out**, **It came in**, or for a pet read without going through, **It did not go out** (read inside) or **It did not come in** (read outside). The other values are deduced, and the list is no longer offered.
3. The following passages update the pet's location and the last event, in the web page and in Home Assistant.

A line headed **record 2** (second event of one report) has so far always been a record without a chip. With the command key, the hub leaves them out once the same one has followed two different pets going through; until then they read **Second event, probably without a chip**. Should one name a pet, it has its own direction values, which the command key does not reach: tell its direction once too. After a new pairing the pets are recognised again by themselves; only the directions must be told again, or the command key captured again.

* Every line of the list is also [published over MQTT](MQTT_HOME_ASSISTANT.md#events-and-debug), whether its chip is that of a pet or not.
* Where the direction was told by hand, a pet that only looks through the flap can be reported as going out. [Setting its position](MQTT_HOME_ASSISTANT.md#positions) corrects it.
* The time of a passage is the time the hub received it, so passages kept by the flap while the hub was unreachable get the time of the reconnection.

## Home Assistant and MQTT

With MQTT configured, the hub appears in Home Assistant through MQTT Discovery, as a **SureFlap Cat Flap** device (the lock mode, the battery, the signal strength of the flap, the Wi-Fi signal of the hub and the last event) and one device per pet, named after it: its location, its name, a location setting and, for a [flap using records](#command-key), its access. Pets are numbered 1 to 8 (the chip slot of a register-based flap), so renaming one keeps its device, entities and history.

Each pet is named under **Manage pets**. **Delete pet** deletes it in the hub, with its chip and position. If the flap still holds its chip, use **Remove from the flap** first, or the next reading adds it back as a new pet. When a pet used another door, set its position on the overview or there with **Inside** / **Outside**, or from Home Assistant.

<a id="ha-language"></a>

**Language:** the entities are in German until you choose **English** under **Language in Home Assistant** in the settings of the hub. This changes their names and their states (`Draussen` becomes `outside`); the entity IDs stay. Adapt dashboards and automations comparing or setting states after a change. This README uses the English names.

The topics, the payloads, the entities and the commands are described in [`MQTT_HOME_ASSISTANT.md`](MQTT_HOME_ASSISTANT.md). An example dashboard section and optional automations are in [`homeassistant/`](homeassistant/README.md).

<a id="ha-dashboard"></a>

### Dashboard for Home Assistant

<p align="center">
  <img src="docs/images/homeassistant.png" width="820" alt="View in Home Assistant: two pets with photo and location, the lock with four buttons, last event, connection, battery and signal strengths">
</p>

The picture shows the German view. Its YAML code in English is in [`homeassistant/dashboard-view.en.yaml`](homeassistant/dashboard-view.en.yaml), for a hub [set to English](#ha-language); the German one is [`dashboard-view.yaml`](homeassistant/dashboard-view.yaml). The view shows who is at home, sets the lock and **Indoor only**, and corrects the location with **Mark as out** / **Mark as in**. It asks before locking. Before locking both ways or keeping the pets out, it warns if a pet is outside.

1. Install the card [button-card](https://github.com/custom-cards/button-card) in HACS.
2. Put the photos of the pets into `config/www/images/` of Home Assistant. The code expects `lilli.jpg` and `rocky.jpg`. If you had to create the folder `www`, restart Home Assistant.
3. Add a view to the dashboard, open the YAML editor from the three-dot menu of its settings and paste the whole content of the file.
4. Replace the names Lilli and Rocky and the file names of the photos with your own. The number in `catflap_pet_1` is the number of the pet in the hub.

The switches **Indoor only** exist only for a [flap using records](#command-key). For other flaps leave out the two cards with `switch.catflap_pet_…_indoor`.

<a id="ha-pet-times"></a>

### Times of its own for each pet

The [curfew](#curfew) applies to all pets. To give each pet its own times, let Home Assistant set its switch **Indoor only** by the clock. There is a blueprint for it, with German texts but working in both languages: [`ausgang_pro_katze.yaml`](homeassistant/blueprints/automation/ausgang_pro_katze.yaml). It needs a [flap using records](#command-key) too.

1. In Home Assistant, under **Settings → Automations & scenes → Blueprints**, click **Import blueprint** and paste this address:

   ```text
   https://github.com/brunoz78/unsure-hub/blob/main/homeassistant/blueprints/automation/ausgang_pro_katze.yaml
   ```

2. Create an automation from it, choose the switch **Indoor only** of the pet (*Katze*) and set the times from which (*Darf hinaus ab*) and until which (*Darf hinaus bis*) it may go out. Create one automation per pet.

Outside its times the pet can still come in, but not go out. The switch can still be set by hand; this holds until the next of the two times, or until the hub or Home Assistant restarts.

Unlike the curfew, this schedule is not stored in the flap. If Home Assistant or the hub fails, the last setting stays until both are running again. A pet slipping through right behind another one is not stopped by **Indoor only** either.

---

## Wireless Updates (OTA)

The firmware speaks the ArduinoOTA protocol (UDP 3232, announced over mDNS). After the first USB installation, from the project folder:

```powershell
$env:OTA_PASSWORD = "the password set on the hub"
pio run -e esp32c5_ota -t upload                              # to unsure-hub.local
pio run -e esp32c5_ota -t upload --upload-port 192.168.1.42   # or by IP address
pio run -e esp32c5_ota -t uploadfs                            # web pages, when data/ changed
```

With the built files (`sureflap_hub.bin` and `sureflap_hub_web.bin` in one folder), Python alone will do, without PlatformIO:

```powershell
python tools/wlan_update.py C:\path\to\folder --hub 192.168.1.42
```

The script (its messages are in German) asks for the OTA password, sends the firmware and the web pages, and then checks that the hub runs the new version.

* The firmware and the web pages are two separate updates: after a change of both, send both, so that they match.
* Uploads are refused until an OTA password is configured.
* The firmware (not the web pages) can also be sent from the browser: **Firmware update** on the configuration page, with the application image (`firmware.bin`, as flashed at `0x20000`), not the merged image.
* The hub connects back to your computer over TCP: allow Python through the firewall.
* `espota` may report success although the hub rejected the image; an `Unexpected response from device: 'ERROR: ...'` line means the update failed and the previous firmware keeps running.
* A new firmware is rolled back automatically if it restarts before running for 20 seconds with Wi-Fi connected.

---

## Flap Clock

A flap [using records](#command-key), as seen so far, never sends the reports the key of its clock is learnt from. The hub therefore does not keep its clock set all the time, but sets it with the command key: once it has worked the key out, and when the clock restarts after a change of batteries. By hand, use **Set the clock of the flap** under **Diagnostics**.

For the others, the hub sets the flap clock from NTP time by itself (registers `34` and `35`, local time of the configured time zone):

* after each hub restart,
* once a day, to correct drift,
* at daylight saving time changes,
* when a flap report shows a wrong hour (at most once an hour).

An unattended write with a wrong key would corrupt the clock, and therefore the curfew. The hub only writes once the hourly reports have ruled out every possible hour offset, which takes **up to 9 hours** after pairing. The even/odd check that enables lock commands is weaker: it does not detect even offsets (e.g. a time zone wrong by 2 hours). A later mismatch revokes such a key. The status page shows the synchronisation state.

> [!NOTE]
> The session key is learned by comparing the flap clock with the hub time, so a flap that is **already off by an hour or more** when it pairs (e.g. after a battery change) cannot be synchronised until the two agree.

---

<a id="curfew"></a>

## Curfew

> [!WARNING]
> A flap using records stores the times and confirms them when they are read back. That it also locks at the time set is checked only with a short window on a single flap so far. Check it at your flap before you rely on it, least of all while you are away.

Between the locking and the unlocking time, pets should be able to come in but not to go out. For a flap using records:

* The times are **in the flap**, not only in the hub, so they should also hold when the hub, the power or the radio fails.
* There are four windows, each with a switch. A window switched off keeps its times. With all of them off there is no curfew.
* **Save** writes all four windows into the flap and reads them back to check. This takes about half a minute, longer with other commands before it. Only **confirmed in the flap's memory** means that they have arrived.
* **Read from the flap** gets the current state, including times set by another hub.
* It needs a [key assigned by the hub](#command-key). The hub assigns it by itself; until then the curfew is not shown.

**Register-based flaps** also store their curfew themselves, with a single window. It shows up once the hub has recognised the flap. The code comes from the original projects and was not tested here.

---

## Troubleshooting

The hub publishes the messages of its protocol decoding on the `sureflap/debug` MQTT topic and prints them on the USB serial console. The **Log** under **Diagnostics** shows them too, with the radio frames.

* **Mistyped Wi-Fi password or can't reach the hub:** after 3 attempts of 90 seconds without Wi-Fi (about 5 minutes), it automatically re-opens the `SureFlap-hub` access point for 5 minutes so you can fix credentials from a phone. Once an OTA password is set, the page asks for it there too. If no page appears, open `http://192.168.4.1/` in the regular browser.
* **Flap won't connect:** make sure the previous hub is unplugged, then read the **Log** under **Diagnostics**:
  * no frame received: bring the ESP32 closer to the flap and press its settings button once (the green light shows the connection mode);
  * only `beaconreq`, or `start` repeated while failed transmissions increase: the flap probably does not hear the replies; bring the ESP32 closer to it.
* **Flap takes no commands** (amber instead of green): the flap is connected, but did not acknowledge the last command. If neither restarting the hub nor changing the batteries helps, press **Search the key again** under **Diagnostics**, then move the door a few times. The hub forgets the command key and [assigns a new one](#command-key). If that fails it works the key out, and cannot send anything to the flap for up to 45 minutes; the flap keeps its lock mode meanwhile. The pets and the settings are kept.
* **Forgotten OTA password:** flash `sureflap_hub_merged.bin` [over USB](#installation) again and configure the hub anew. All settings and the flap state are lost.
* **Factory reset over Wi-Fi:** write `factory reset` in a text file and send it as a file system image with the OTA password: `python espota.py -i <hub address> -a <OTA password> -s -f reset.txt` (`espota.py` is in `.pio/packages/framework-arduinoespressif32/tools`). The hub erases all its settings and the flap state, command key included, then starts as on first use: the `SureFlap-hub` access point.
* **Commands fail asking to capture the key in listening mode:** a flap using records has no command key yet, or has started a new session (batteries, pairing, another hub): **Key search** on the status page shows how far the hub is with [working it out](#command-key); it can also be captured in listening mode.
* **Lock commands fail with `waiting for key verification`, or the log says `Holding key`:** by design, the hub waits to confirm the flap's clock across an even and an odd hour before enabling writes, so a wrong time zone or drifted clock can never flip a lock mode. Check the time zone setting, that the hub shows the right time, and that the flap clock matched it when pairing.
* **Lock commands confirm in HA, but the physical pins don't move:** make sure the flap's physical rotary dial is in **Position 1 (Unlocked)** — other dial positions override wireless lock commands. Also check battery voltage (below `4.9 V` the motor can stall).
* **Entries work, but exits are never detected:** some Connect units emit `0x61` for both entries and normal-speed exits (`0x40` for peeks, `reg 621` only for fast unchipped exits). Tick **Toggle inside / outside** on the configuration page so `0x61` toggles `inside ↔ outside` while unlocked and forces `in` during Curfew / Keep In / Locked. Use `select.catflap_pet_<slot>_location` for manual corrections.
* **Weak signal or dropouts:** move the hub closer to the flap; it only needs power and Wi-Fi. As a rule of thumb stay within 10 metres; thick walls and metal shorten that. The flap always uses channel 15 (2425 MHz): set 2.4 GHz Wi-Fi nearby to channel 1 or 11 if you can. The 5 GHz Wi-Fi of the hub does not interfere.
* **Duplicate `_2` sensors in Home Assistant:** make sure no other bridge publishes to the same broker, remove the stale entities (**Settings → Devices & services → Entities**), and restart the hub.
* **The clock of the flap is wrong after changing batteries:** removing the batteries resets it; see the note under [Flap Clock](#flap-clock). For a flap using records, the hub works out its [command key](#command-key) again and then sets its clock.

---

## Returning to the Official SureFlap Hub

Your flap's learned pet microchips are stored inside the flap itself, so switching back takes under a minute:

1. Unplug or power off the ESP32-C5 (mandatory if it uses the address of the official hub).
2. Plug in your official SureFlap Hub and wait for its ears to turn solid green.
3. Press the pairing/cog button on the flap (or pull and re-insert its batteries) so it re-associates with the official hub.

---

## Protocol Documentation

See [`docs/PROTOCOL.md`](docs/PROTOCOL.md) for the full IEEE 802.15.4 / MiWi handshake, XOR keystream auto-learning math, universal checksum invariant (`XOR(plain[4..L-1]) == 0x2C`), and register map.

## Development

<a id="build"></a>

### Build and flash it yourself

With [PlatformIO](https://platformio.org/), from the project folder (on Windows use PowerShell or CMD, not Git Bash):

```bash
pio run -t upload                # firmware
pio run -t uploadfs -t monitor   # web pages (data/), then the serial log
```

Both are needed: without its web pages, the hub answers `Asset missing` and cannot be configured.

Or with ESP-IDF 5.5, where the web pages are written separately too:

```bash
idf.py set-target esp32c5 && idf.py build flash
python tools/pack_web.py data build/web
python $IDF_PATH/components/spiffs/spiffsgen.py 0x20000 build/web build/storage.bin
esptool.py --chip esp32c5 write_flash 0x3A0000 build/storage.bin
```

### Web pages and tests

The web pages are in `data/` (HTML, CSS and JavaScript). They are not part of the firmware: they live on their own SPIFFS partition (`storage` in `partitions.csv`), written with `pio run -t uploadfs`, so changing one needs no new firmware. `{{NAME}}` markers are replaced by `src/web_ui.c`; the status page reads `/api/status`, and `/api/log` while its debug log is open. That log keeps the latest lines in memory (`src/debug_log.c`); reading it needs no password, so no line may carry a key. A new web file needs a route in `src/web_ui.c`.

The protocol logic (`src/flap.c`), the records (`src/record.c`), the key the hub assigns to the flap (`src/surenet_key.c`), the reading of the frames in listening mode (`src/listen.c`), the capture of a command (`src/capture.c`), the raw dump (`src/rawdump.c`) and the signal strength (`src/rssi.c`) are tested on the host:

```bash
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/flap.c src/record.c src/surenet_key.c test/test_flap.c -lm -o test_flap && ./test_flap
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/record.c src/surenet_key.c test/test_record.c -o test_record && ./test_record
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/listen.c test/test_listen.c -o test_listen && ./test_listen
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/capture.c test/test_capture.c -o test_capture && ./test_capture
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/rawdump.c test/test_rawdump.c -o test_rawdump && ./test_rawdump
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/redact.c src/surenet_key.c src/record.c test/test_redact.c -o test_redact && ./test_redact
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/session.c test/test_session.c -o test_session && ./test_session
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/rssi.c test/test_rssi.c -o test_rssi && ./test_rssi
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/surenet_key.c test/test_surenet_key.c -o test_surenet_key && ./test_surenet_key
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/flap.c src/record.c src/surenet_key.c test/test_assign.c -lm -o test_assign && ./test_assign
```

## Project layout

| Path | Content |
| --- | --- |
| `src/main.c` | entry point: 802.15.4 radio and Wi-Fi |
| `src/flap.c`, `src/flap.h` | protocol decoding and pet state machine, in plain C |
| `src/listen.c`, `src/listen.h` | listening mode: frames of the flap and of another hub told apart, in plain C |
| `src/record.c`, `src/record.h` | records of some flaps: setting commands and the key to send them, in plain C |
| `src/capture.c`, `src/capture.h` | capture of a whole command of another hub, in plain C |
| `src/session.c`, `src/session.h` | the sign-in of a browser: form and duration of its cookie, in plain C |
| `src/redact.c`, `src/redact.h` | keeps the key of the flap out of the log, in plain C |
| `src/rawdump.c`, `src/rawdump.h` | raw dump of the last frames heard from another hub, in plain C |
| `src/rssi.c`, `src/rssi.h` | average of the signal strengths (flap, Wi-Fi), in plain C |
| `src/bridge.c` | MQTT, Home Assistant discovery, time and saved flap state |
| `src/web_ui.c`, `src/captive_dns.c` | web interface, captive portal of the setup network |
| `src/hub_config.c` | configuration stored in flash |
| `src/ota.c` | ArduinoOTA-compatible updates |
| `src/debug_log.c`, `src/status_led.c` | debug log of the status page, status LED |
| `data/` | web interface, on its own SPIFFS partition |
| `test/` | tests of the plain C modules, run on the computer |
| `homeassistant/` | dashboard view, dashboard section, automations and blueprint, with their installation notes |
| `MQTT_HOME_ASSISTANT.md` | MQTT topics, Home Assistant entities and commands |
| `docs/PROTOCOL.md` | protocol reference |
| `tools/wlan_update.py` | sends the firmware and the web pages over Wi-Fi, without PlatformIO |
| `docs/images/` | pictures of the web interface, with made-up data |
| `platformio.ini`, `CMakeLists.txt`, `sdkconfig.defaults`, `partitions.csv` | build and flash layout, for PlatformIO and ESP-IDF |

## Credits & License

Protocol register definitions build upon the reverse-engineering work of the [PetHubLocal](https://github.com/plambrechtsen/pethublocal) community. Released under the [MIT License](LICENSE).
