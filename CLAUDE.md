# CLAUDE.md – Unsure Hub (Fork brunoz78)

Arbeitsnotizen für Claude Code. Sprache im Projekt: **Deutsch** (Commits und Code-Kommentare dürfen englisch sein, wie upstream).

## Ziel

Eine SureFlap **Microchip Cat Flap Connect** ohne Sure-Petcare-Cloud und ohne offiziellen Hub
lokal steuern: Ein ESP32-C5 spricht per IEEE 802.15.4 / MiWi direkt mit der Klappe und
meldet sich per MQTT Discovery bei Home Assistant.

Zuerst wird **nur an der Reserveklappe** getestet. Die produktive Klappe
läuft vorerst weiter über den offiziellen Hub und die HA-Integration `surepetcare`.

## Herkunft des Codes

| Repo | Rolle | Stand bei Fork |
|---|---|---|
| `simondo/unsure-hub` | Original (ESP32-C5 + Python/Docker-Bridge, registerbasierte Klappen) | `75ef830` (2026-12-02) |
| `kayl669/unsure-hub` | **Basis dieses Forks**: Bridge durch eigenständige C5-Firmware ersetzt, Support für Klappen mit „Records“, Mithör-Modus, Web-UI, OTA | `6e55e88` (2026-12-29) |
| `sargeantpepper/unsure-hub` | Branch `keysearch`: Command-Key-Suche je Sitzung, Batterie in % und Batterietyp (Alkaline/NiMH), Einzeltier-Richtung, Browser-Firmware-Update | `e123a3b` (2026-12-26) |
| `erasma/unsure-hub` | Schnappschüsse mit fertiger C5-Firmware, Doku `docs/CURFEW-MODE.md`, `docs/UPDATE-2026-12-16.md` | 2026-12-25 |
| `ambernachan/sureflapper` | Alternative für ESP32-C6, Klappen mit neuer Firmware (noch nicht im Fork) | – |
| PetHubLocal (`plambrechtsen/pethublocal`) | Protokoll-Reverse-Engineering, Grundlage aller Projekte | – |

Lizenz: MIT (von upstream übernehmen, Autoren nennen).

Backup aller Stände vom 2026-12-29: `unsure-hub-backup-2026-12-29.bundle`
(`git clone unsure-hub-backup-2026-12-29.bundle` stellt alle Branches wieder her).

### Remotes

```bash
git remote add upstream       https://github.com/kayl669/unsure-hub
git remote add simondo        https://github.com/simondo/unsure-hub
git remote add sargeantpepper https://github.com/sargeantpepper/unsure-hub
git remote add erasma         https://github.com/erasma/unsure-hub
git fetch --all
```

### Branch-Konvention

- `main` = `kayl669/main` plus eigene, getestete Änderungen. Nur das wird geflasht.
- `archiv/<quelle>__<branch>` = unveränderte Archivkopien vom 2026-12-29 (z. B. `archiv/sargeantpepper__keysearch`, `archiv/origin__main` = simondo). Seit 2026-12-30 nur noch lokal und im Bundle, auf GitHub gelöscht. Nie ändern, nicht wieder pushen.
- Eigene Arbeit in Feature-Branches, Merge nach `main` erst nach Test an der Reserveklappe.
- Upstream-Updates **nicht automatisch** übernehmen. Erst `git log main..upstream/main` lesen, dann gezielt mergen.

## Hardware

- 2× **DFRobot FireBeetle 2 ESP32-C5** (DFR1222), 4 MB Flash, kein PSRAM. Bezugsquelle Bastelgarage. **Bestellt, noch nicht geliefert** (Stand 2026-12-29).
  - PlatformIO-Board `esp32-c5-devkitc1-n4` passt laut upstream.
  - Status-LED: upstream nutzt GPIO27 (WS2812, Waveshare/DevKitC). Beim FireBeetle in `src/status_led.h` (`HUB_LED_GPIO`) prüfen, ggf. `-1`.
- 1× **FireBeetle 2 ESP32-C6** (DFR1075) – Reserve bzw. für `sureflapper`.
- Vorhanden, aber **ohne 802.15.4** und daher nicht als Hub nutzbar: ESP32-WROOM-32U, NodeMCU ESP8266.
- Löten nicht nötig: Flashen und Betrieb über USB-C.

## Umgebung

- Home Assistant: HAOS-VM auf Proxmox (Adresse nicht im Repo). Der MQTT-Broker läuft in Home Assistant.
- Zigbee2MQTT mit ca. 94 Geräten (SLZB-MR1U). **Zigbee-Kanal prüfen**: Die SureFlap funkt auf 802.15.4-Kanal **15** (PAN `0x3421`). Der Z2M-Kanal sollte weit davon weg liegen.
- WLAN: UniFi. Der C5 soll **nur 5 GHz** nutzen. Geplant: eigene DHCP-Reservierung (IP TODO).
- Entwicklungsrechner: Windows 11. Bevorzugt werden die Kommandozeile und vollständige, lauffähige Skripte.

## Build & Flash

```bash
pio run                                  # bauen
pio run -t upload -t monitor             # per USB flashen + seriellen Log zeigen (115200)
pio run -t uploadfs                      # Webseiten (data/) auf SPIFFS
OTA_PASSWORD=... pio run -e esp32c5_ota -t upload   # per WLAN
```

Hinweise von upstream:
- `upload_speed` muss 115200 bleiben. 460800 hängt am nativen USB-Serial/JTAG.
- Nach Änderungen an `sdkconfig.defaults` die Datei `sdkconfig.<env>` löschen.
- PlatformIO-Plattform ist gepinnt (`pioarduino 55.03.313` = ESP-IDF 5.5.6). Nicht auf „stable“ wechseln.
- Unit-Tests in `test/` (C).

## Offene Aufgaben

1. [x] GitHub-Fork `brunoz78/unsure-hub` angelegt (2026-12-29, alle Branches von kayl669)
   [x] Archiv-Branches aus dem Bundle und diese CLAUDE.md gepusht (2026-12-29)
2. [ ] GitHub Action: Firmware bei Push bauen, `.bin` als Release-Asset ablegen
3. [ ] `sargeantpepper/keysearch` auf `main` mergen bzw. cherry-picken. Konflikte vor allem in `src/flap.c`
4. [ ] Batterie-Fix aus dem Original prüfen (`simondo 75ef830`: Uhr und Curfew nach Batteriewechsel selbst wiederherstellen) und für die Firmware-Variante nachbauen
5. [ ] Firmware-Variante der Reserveklappe bestimmen: registerbasiert oder „Records“
6. [ ] Erstinbetriebnahme an der Reserveklappe: Pairing, Lock-Modi, Durchgänge, Batterie, Curfew
7. [ ] Mithör-Modus neben dem offiziellen Hub testen (zweiter C5)
8. [ ] HA-Dashboard: Kacheln aus `homeassistant/dashboard-card.yaml` auf Mushroom umbauen, GUI-editierbar
9. [ ] Später eventuell: Umstieg der produktiven Klappe, Entfernen der Cloud-Integration

## Sicherheitsregeln

- Das Drehrad an der Klappe muss auf **Position 1 (Unlocked)** stehen, sonst reagiert die Motorsperre nicht auf Funkbefehle.
- Nie Code an der produktiven Klappe testen, solange Tiere darauf angewiesen sind.
- Curfew immer **in der Klappe** speichern (onboard), damit sie auch bei WLAN-, HA- oder Hub-Ausfall gilt.
- Zurück zum offiziellen Hub: siehe README, Abschnitt „Zurück zum offiziellen SureFlap-Hub“.
- Keine Secrets (WLAN, MQTT, OTA-Passwort) ins Repo. Konfiguration läuft zur Laufzeit über NVS bzw. den Setup-Hotspot.
