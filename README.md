# Unsure Hub – lokaler ESP32-C5-Hub für die SureFlap-Katzenklappe

**Deutsch** | [English](README.en.md)

> [!NOTE]
> Dies ist ein Fork von [kayl669/unsure-hub](https://github.com/kayl669/unsure-hub), das auf [simondo/unsure-hub](https://github.com/simondo/unsure-hub) aufbaut. Die Schlüsselsuche und die Batterieanzeige in Prozent stammen aus [sargeantpepper/unsure-hub](https://github.com/sargeantpepper/unsure-hub). Was an eigener Hardware geprüft ist, steht unter [Stand der Tests](#stand-der-tests). Beobachtungen mit einem Datum vor dem 30.12.2026 stammen aus diesen Projekten.

Ein **vollständig lokaler Ersatz für den SureFlap / Sure Petcare Connect Hub** auf Basis eines **ESP32-C5** (rund 10 Franken, WLAN mit 5 GHz und IEEE 802.15.4), der über MQTT direkt mit **Home Assistant** spricht.

Kein Cloud-Konto, kein offizieller SureFlap-Hub, kein Begleitserver, keine TLS-Tricks und keine Abos: nur direkte Kommunikation per 802.15.4 / MiWi zwischen dem ESP32-C5 und der SureFlap Microchip Cat Flap Connect (Pet Door Connect ungetestet).

```
┌──────────────────────┐  802.15.4 Kanal 15 (PAN 0x3421)  ┌────────────────────┐   MQTT Discovery (WLAN 5 GHz)   ┌────────────────┐
│ SureFlap Pet Door /  │ ◄──────────────────────────────► │   ESP32-C5-Board   │ ◄─────────────────────────────► │ Home Assistant │
│ Cat Flap Connect     │  Meldungen + 0x09-Befehlsfenster │  (ESP-IDF v5.5+)   │       (eigener MQTT-Broker)     │  Dashboard     │
└──────────────────────┘                                  └────────────────────┘                                 └────────────────┘
```

> [!IMPORTANT]
> Diese Seite beschreibt die Firmware im Zweig [`feature/keysearch`](https://github.com/brunoz78/unsure-hub/tree/feature/keysearch). Der Code in `main` ist noch älter: Die gezeigte Weboberfläche, die Schlüsselsuche und die Signalstärke kommen erst nach dem Durchgangstest dazu. Zum Bauen bis dahin `feature/keysearch` verwenden.

## Inhalt

- [Weboberfläche](#weboberflaeche)
- [Funktionen](#funktionen)
- [Hardware](#hardware)
- [Stand der Tests](#stand-der-tests)
- [Schnellstart](#schnellstart)
- [Home Assistant und MQTT](#home-assistant-und-mqtt)
- [Updates über WLAN](#updates-ueber-wlan)
- [Uhr der Klappe](#uhr-der-klappe)
- [Curfew (Ausgangssperre)](#curfew)
- [Fehlersuche](#fehlersuche)
- [Zurück zum offiziellen Hub](#zurueck-zum-offiziellen-hub)
- [Protokoll](#protokoll)
- [Entwicklung](#entwicklung)
- [Projektaufbau](#projektaufbau)

<a id="weboberflaeche"></a>

## Weboberfläche

Der Hub bringt seine eigene Webseite mit, auf Deutsch und Englisch. Namen, Chipnummern, Zeiten und Netzwerkangaben in den Bildern sind erfunden.

<p align="center">
  <img src="docs/images/status-de.png" width="620" alt="Statusseite mit Verriegelung, Batterie, Signalstärke, Tieren und Durchgängen">
</p>

Unter **Tiere** steht zu jedem Tier, ob es drinnen oder draussen ist, ob die Klappe seinen Chip kennt und was es darf. **Durchgänge** listet, wer wann durch die Klappe ging.

<p align="center">
  <img src="docs/images/phone-de.png" width="260" alt="Statusseite auf dem Handy, helle Darstellung">
  &nbsp;
  <img src="docs/images/phone-dark-de.png" width="260" alt="Statusseite auf dem Handy, dunkle Darstellung">
</p>

Die Seite passt sich dem Handy und der hellen oder dunklen Darstellung des Geräts an.

Auf der Karte **Ausgangssperre** lassen sich bis zu vier Zeitfenster setzen, in denen der Hub die Klappe auf «Nur hinein» stellt ([experimentell](#curfew)):

<p align="center">
  <img src="docs/images/curfew-de.png" width="620" alt="Karte Ausgangssperre mit vier Zeitfenstern">
</p>

Einstellungen für WLAN, MQTT, Klappe und Uhr (hier der obere Teil der Seite):

<p align="center">
  <img src="docs/images/config-de.png" width="520" alt="Einstellungen für WLAN und MQTT">
</p>

## Funktionen

* **Lokale Steuerung in beide Richtungen:** Der Verriegelungsmodus (**Unlocked**, **Keep In**, **Keep Out**, **Locked**, **Curfew**) lässt sich direkt in Home Assistant setzen.
* **MQTT Discovery für Home Assistant:** ein Gerät **SureFlap Katzenklappe** mit Batterie, Curfew und Auswahlliste für den Verriegelungsmodus, dazu ein Gerät pro Tier mit Aufenthaltsort und einer Liste, um ihn zu korrigieren. Weder HA-Token noch YAML nötig.
* **Automatische Uhr und Curfew in der Klappe (registerbasierte Klappen):** Der Hub hält die Uhr der Klappe auf NTP-Zeit. Die Statusseite schreibt die Curfew-Zeiten in die Register der Klappe (`519–523`), sodass sie auch bei Ausfall von WLAN oder Home Assistant gelten.
* **Tiere und Messwerte in Echtzeit:** drinnen/draussen pro Tier (mit wählbarem Umschaltmodus für Pet Door Connect-Geräte, die `0x61` für Eintritte und für Austritte in normalem Tempo senden), Erkennung von `0x40` (Tier hat nur hineingeschaut, `looked in`), letztes Ereignis, Signalstärke der Klappe, Batteriespannung und -prozent (gerechnet für die auf der Konfigurationsseite gewählten Zellen: Alkaline oder 4 bzw. 5 NiMH-Akkus), Uhr der Klappe und Curfew-Zustand.
* **Durchgänge aus langen Meldungen:** [Tiere werden an ihrer Chipnummer erkannt](#durchgaenge). Die Richtung wird mit dem [Command Key](#command-key) gelesen oder einmal auf der Statusseite angegeben.
* **Selbstlernender Sitzungsschlüssel:** Der Hub ermittelt den XOR-Schlüsselstrom jeder Sitzung beim Koppeln und prüft ihn gegen die NTP-Zeit, bevor er ein Register schreibt.
* **WLAN und 802.15.4 auf einem Chip:** Der ESP32-C5 hat nur ein Funkteil. Es wird über die Koexistenzsteuerung von ESP-IDF und den Schlafmodus des WLAN-Modems geteilt. Der Hub verbindet sich nur über 5 GHz.
* **Übernahme von einem bisherigen Hub:** Mit dessen Funkadresse spricht die Klappe weiter mit «ihrem» Hub, ohne neu zu koppeln. Mit jeder anderen Adresse (standardmässig der aus der MAC des ESP32 gebildeten) koppelt sie neu, sobald ihre Taste gedrückt oder die Batterien wieder eingesetzt werden.
* **Status-LED:** die RGB-LED auf dem Board. Grün: Klappe verbunden. Violett: verbunden, und ein Tier ist draussen. Orange blinkend: Hub wartet auf sie. Blau: [Mithörmodus](#mithoeren). Rot blinkend: kein WLAN.
* **Mithörmodus:** Auf der Statusseite einschaltbar. Der Hub bleibt stumm und [protokolliert den Austausch der Klappe mit einem anderen Hub](#mithoeren).
* **Klappen mit «Records»:** Mit einem Schlüssel, den der Hub [selbst ermittelt oder im Mithörmodus lernt](#command-key), lassen sich Verriegelungsmodus, ein vom Hub angewendeter Curfew und die Rechte jedes Tiers in Home Assistant oder auf der Weboberfläche setzen, Durchgänge verfolgen und die Batterie der Klappe ablesen. Beim Verbinden [liest der Hub die Chips der Klappe](#chips-der-klappe).
* **Weboberfläche und Updates über WLAN:** Statusseite mit Funkprotokoll, Konfigurationsseite und Updates nach dem ArduinoOTA-Protokoll. Die Oberfläche gibt es auf Deutsch und Englisch, umschaltbar oben auf der Seite (**DE** / **EN**, jeder Browser merkt sich seine Wahl). Die Texte in Home Assistant sind deutsch. In den MQTT-Topics, in der API und im Log bleiben die englischen Namen: **Unlocked** heisst auf der Statusseite und in Home Assistant «Entriegelt» (als Recht eines Tiers «Frei»), **Keep In** «Nur hinein», **Keep Out** «Nur hinaus», **Locked** «Verriegelt» (als Recht «Gesperrt»), **Indoor only** «Nur drinnen» und **Curfew** «Ausgangssperre».

---

<a id="hardware"></a>

## Hardware und Kompatibilität

* **ESP32-C5-Board:** Dieser Fork läuft auf dem **DFRobot FireBeetle 2 ESP32-C5** (DFR1222, 4 MB Flash, USB-C), gekauft bei [Bastelgarage](https://www.bastelgarage.ch/firebeetle-2-esp32-c5-iot-development-board). Löten ist nicht nötig, Strom und Firmware kommen über USB-C. Andere ESP32-C5-Boards mit mindestens 4 MB Flash sollten auch gehen (z. B. ESP32-C5-DevKitC-1). Der C5 vereint **5-GHz-WLAN** und **IEEE 802.15.4** auf einem Chip.
* **Status-LED:** voreingestellt ist die WS2812 an GPIO27 des Waveshare ESP32-C5-MINI-KIT und des ESP32-C5-DevKitC-1. Für ein anderes Board `HUB_LED_GPIO` in `src/status_led.h` anpassen (`-1` schaltet sie ab).
* **Getestete Klappe:** **SureFlap Microchip Cat Flap Connect** (auf dem Typenschild der hier verwendeten Klappe steht `IDSCF`, die App von Sure Petcare zeigt Firmware `335.422`), mit einer Firmware, die [Records verwendet](#command-key) (in diesem Fork und bei kayl669), und mit registerbasierter Firmware (nur in den Ursprungsprojekten). Das Drehrad an der Klappe muss auf **Position 1 (Unlocked)** stehen, damit die Motorsperre auf Funkbefehle reagiert.
* **Ungetestet (evtl. sind Register oder Richtungen anzupassen):** SureFlap Microchip Pet Door Connect (DualScan), Microchip Pet Feeder Connect und Felaqua Connect.
* Ein MQTT-Broker (z. B. das Mosquitto-Add-on von Home Assistant) und NTP-Zugang aus dem eigenen Netz.

<a id="stand-der-tests"></a>

### Stand der Tests

Geprüft am 30.12.2026 mit dem FireBeetle 2 ESP32-C5 und einer Klappe mit Records, ohne offiziellen Hub:

| Funktion | Ergebnis |
| --- | --- |
| Klappe mit der eigenen Adresse des Hubs koppeln | funktioniert |
| [Command Key](#command-key) ohne offiziellen Hub ermitteln | funktioniert |
| Schlüssel nach einem Batteriewechsel | Nach vier Wechseln meldete sich die Klappe immer mit derselben Sitzung. Der gespeicherte Schlüssel galt weiter, auch nach einem gleichzeitigen Stromausfall von Hub und Klappe. |
| Zurücksetzen der Klappe (Zahnrad rund 10 Sekunden drücken) | löscht die Tiere und die Zeiten der Ausgangssperre in der Klappe, Sitzung und Schlüssel blieben erhalten |
| Tiere danach neu anlernen | funktioniert, der Hub erkennt sie wieder und zeigt sie als angelernt |
| Uhr der Klappe nach einem Batteriewechsel | wird automatisch neu gestellt |
| **Entriegelt** und **Verriegelt** | mit einem Tier an der Klappe bestätigt |
| Chips lesen, Tiere erkennen | funktioniert, auch wenn das Tier nicht hindurchgeht |
| Home Assistant über MQTT | Anzeige sowie Umschalten auf **Verriegelt** und **Entriegelt** bestätigt |
| Signalstärke der Klappe, auf der Statusseite und in Home Assistant | funktioniert |
| Durchgang hinein und hinaus | noch nicht geprüft |
| **Nur hinein**, **Nur hinaus**, Rechte einzelner Tiere | noch nicht geprüft |
| Ausgangssperre, vom Hub gesteuert | **experimentell**: schaltete zur eingestellten Zeit um, mit einem Tier noch nicht geprüft |
| Ausgangssperre, in der Klappe gespeichert | **experimentell**: Lesen funktioniert, Geschriebenes übernahm die Klappe nicht |

> [!WARNING]
> **Sicherheit der Tiere und Haftungsausschluss:** Dies ist ein unabhängiges, per Reverse Engineering entstandenes Open-Source-Projekt. Es steht **in keiner Verbindung zu Sure Petcare / SureFlap** und wird von dort weder unterstützt noch empfohlen (alle Produktnamen und Marken gehören ihren Inhabern). Softwarefehler, Funkstörungen oder Stromausfall können dazu führen, dass die Klappe ein Tier unerwartet ein- oder aussperrt. Prüfe das Verhalten der Verriegelung gründlich, bevor du dich darauf verlässt, lass den Curfew in der Klappe als Rückfallebene eingerichtet, sofern sie das unterstützt (siehe [Curfew](#curfew)), und verlass dich für das Wohl deines Tiers nie allein auf dieses Projekt.

---

## Schnellstart

### 1. ESP32-C5 über USB flashen

Mit [PlatformIO](https://platformio.org/) im Projektordner (unter Windows PowerShell oder CMD verwenden, nicht Git Bash):

```bash
pio run -t upload                # Firmware
pio run -t uploadfs -t monitor   # Webseiten (data/), danach das serielle Log
```

Es braucht beides: Ohne die Webseiten antwortet der Hub mit `Asset missing` und lässt sich nicht konfigurieren.

Oder mit ESP-IDF 5.5, wo die Webseiten ebenfalls separat geschrieben werden:

```bash
idf.py set-target esp32c5 && idf.py build flash
python $IDF_PATH/components/spiffs/spiffsgen.py 0x20000 data build/storage.bin
esptool.py --chip esp32c5 write_flash 0x3A0000 build/storage.bin
```

### 2. Hub konfigurieren

1. Mit dem offenen WLAN **`SureFlap-hub`** (2,4 GHz) verbinden. Die Konfigurationsseite sollte sich von selbst öffnen, sonst **`http://192.168.4.1/`** aufrufen.
2. WLAN (ein 5-GHz-Netz), Ländercode, MQTT-Server und Zugangsdaten, Zeitzone und ein **OTA-Passwort** eintragen und speichern. Die Tiere werden auf der Statusseite benannt, sobald die Klappe sie gemeldet hat.

Danach ist die Seite des Hubs unter **`http://unsure-hub.local/`** (oder seiner IP-Adresse) erreichbar: Status, **Einstellungen** (`/config`) und Neustart. Konfiguration und Neustart sind per HTTP Basic geschützt (Benutzer `admin`, Passwort = OTA-Passwort). Die Einstellungen liegen im NVS-Flash und bleiben bei Updates erhalten.

* **Zeitzone:** eine POSIX-TZ-Angabe (Standard `CET-1CEST,M3.5.0,M10.5.0/3`, Mitteleuropa; Grossbritannien: `GMT0BST,M3.5.0/1,M10.5.0`). Sie muss zur Uhr der Klappe passen. Eine Klappe, die vorher an einem offiziellen Hub hing, führt ihre Uhr in UTC: dann `UTC0` verwenden (Zeiten und Curfew sind dann ebenfalls in UTC).

### 3. Katzenklappe verbinden

Auf der Statusseite **Log** (unter **Diagnose**) öffnen, um die Verbindung zu verfolgen. Der Funk startet etwa 10 Sekunden nach der WLAN-Verbindung (`started 802.15.4 on ch 15 PAN 0x3421`), dann:

| Zeile | Bedeutung |
|---|---|
| `beaconreq` | die Klappe sucht einen Hub |
| `assoc`, dann `start` | sie meldet sich an |
| `online`, alle paar Sekunden | sie ist verbunden |
| `data` | sie sendet Meldungen; auf der Statusseite erscheint **Sitzung der Klappe** |

Verriegelungsbefehle werden abgelehnt, bis der Hub den Sitzungsschlüssel über eine gerade und eine ungerade Stunde gegen die Uhr der Klappe geprüft hat. Der [automatische Uhrabgleich](#uhr-der-klappe) beginnt einige Stunden später. Eine Klappe [mit Records](#command-key) braucht stattdessen ihren Command Key.

<a id="uebernahme"></a>

#### Einen bisherigen Hub übernehmen

Diese Methode wurde mit einer Klappe getestet, die vorher an einem offiziellen Hub hing. Der ESP32 benutzt dabei die Funkadresse dieses Hubs. Ist sie einmal gesetzt, **dürfen die beiden nie gleichzeitig eingeschaltet sein**, ausser der ESP32 [hört nur mit](#mithoeren).

1. Auf der Statusseite **Mithören starten** drücken: Der ESP32 protokolliert die Funkpakete und beantwortet keine.
2. Den bisherigen Hub einstecken und warten, bis die Klappe mit ihm verbunden ist (nötigenfalls die Einstelltaste der Klappe drücken).
3. In der Karte **Diagnose** zeigt die Tabelle der gehörten Adressen die Klappe und diesen Hub.
4. **Den bisherigen Hub ausstecken.**
5. In der Zeile dieses Hubs **Diese Adresse verwenden** drücken: Dieser Hub hat nun die Adresse des bisherigen und behält sie über Neustarts (**Neu bilden** kehrt zur Adresse aus der MAC des Chips zurück). Auf der Konfigurationsseite gibt es dafür kein Feld.
6. **Mithören beenden** drücken.
7. Die Klappe sucht ihren Hub von selbst, in Schüben im Abstand von etwa einer Minute.

#### Mit der eigenen Adresse des ESP32 koppeln

Alle anderen Hubs ausstecken, dann die Einstelltaste (Zahnrad) der Klappe drücken (oder die Batterien kurz entfernen, falls sie mit keinem anderen Hub gekoppelt ist). Dieser Weg ist an einer Klappe mit Records [bestätigt](#stand-der-tests). Bleibt es bei `beaconreq`, die Übernahme verwenden.

Beobachtet an einer Klappe mit Records, die der Adresse eines offiziellen Hubs folgte (2026-12-09). **Neu bilden** hatte dem Hub die Adresse aus seiner eigenen MAC gegeben, der offizielle Hub war ausgesteckt und blieb es:

* Die Klappe folgte nicht von selbst: Ihre Pakete an die alte Adresse verwarf das Funkteil, und in den 9 beobachteten Minuten sendete sie sonst nichts.
* Nach dem Druck auf ihre Taste sendete sie `beaconreq`, `assoc` und `start` und meldete sich danach wieder alle 5 s.
* **Sitzung und früher gelernter Command Key blieben erhalten:** Der Hub sendet die Nachricht `0e` nicht, mit der der offizielle Hub eine Sitzung eröffnet. Der Speicher der Klappe liess sich mit diesem Schlüssel lesen (die vier Chips mit ihren Rechten). Zuvor hatte die Klappe eine Weile einen Record ihres Verriegelungsmodus wiederholt, statt zu antworten; das Log zeigt das als `answer not understood`. Das erste Auslesen endete nach 30 Minuten, ein zweites sofort.
* Die Taste der Klappe startet auch das Hinzufügen eines Tiers. Der Hub liest das als `a pet was added at the flap`.

Der Schlüssel hängt also an der Sitzung der Klappe und nach bisheriger Beobachtung nicht an der Funkadresse. Eine neue Sitzung (etwa durch einen anderen Hub, der eine eröffnet) verlangt aber einen neuen Schlüssel, den der Hub [selbst ermittelt](#command-key) oder im [Mithörmodus](#mithoeren) lernt. Kehrt man zur Adresse des anderen Hubs zurück, bevor sich die Klappe neu angemeldet hat, folgt sie wieder mit derselben Sitzung.

<a id="mithoeren"></a>

#### Mithörmodus

**Mithören starten** auf der Statusseite macht den ESP32 zum Beobachter der Klappe und eines anderen Hubs, etwa um zu untersuchen, was diese Firmware noch nicht sendet.

* Es wird nichts gesendet, nicht einmal Empfangsbestätigungen. Der andere Hub darf darum dieselbe Funkadresse haben.
* Jeder Hub des Netzes wird gehört, egal mit welcher Funkadresse: Die Karte **Diagnose** listet die Adressen (bis zu 8, die Klappe inbegriffen) mit ihrer Rolle, der Zahl der Pakete und dem Zeitpunkt des letzten. **Filtern** oder die Liste **Log von** beschränkt das Log auf die Pakete eines Hubs und die an ihn gerichteten der Klappe. Erneutes Starten oder Beenden des Mithörens zeigt wieder alle.
* Das Log zeigt die Pakete beider so, als wären es die eigenen des ESP32: die der Klappe als empfangen (`beaconreq`, `assoc`, `start`, `online`, `data`, `ack`, `txcmd-ack`, `resync`), die des anderen Hubs als gesendet (`txbeacon`, `txassoc`, `txstart`, `txsleep`, `txwake`, `txack`, `txcmd`). `unknown` und `txunknown` sind Nachrichten, die die Firmware nicht benennen kann. Ein Paket, dessen Absender noch unklar ist, steht vollständig als `raw` im Log.
* Regelmässige Meldungen und die Antworten, die die Klappe wieder schlafen schicken, werden mit einem Zähler zusammengefasst; nur die jeweils letzte erscheint.
* Die Meldungen der Klappe werden wie üblich ausgewertet: [Durchgänge](#durchgaenge) erscheinen in der Liste, und Home Assistant folgt den Tieren weiter. Befehle an die Klappe werden abgelehnt.
* Der ESP32 hält nur die letzten 60 Zeilen. Die Statusseite offen lassen: Sie behält alle empfangenen, meldet verpasste (ein Browser kann verdeckte Tabs verlangsamen), und **Log speichern** lädt sie herunter. **Log leeren** leert das Log auf der Seite und auf dem ESP32, mit dem Passwort der Konfigurationsseite.
* Der Modus bleibt über Neustarts und Updates erhalten. Die LED ist blau.

Den ESP32 so aufstellen, dass er beide hört. Er teilt sein Funkteil mit dem WLAN, darum kann ein Paket verloren gehen: Was aufgezeichnet werden soll, wiederholen.

> [!IMPORTANT]
> Das Mithören **vor** dem Einstecken des anderen Hubs starten. Haben beide dieselbe Funkadresse, den anderen Hub ausstecken, bevor **Mithören beenden** gedrückt, die Einstellungen gelöscht oder eine ältere Firmware installiert wird, die diesen Modus nicht kennt.

<a id="command-key"></a>

#### Befehle für eine Klappe mit Records

Manche Klappen nehmen ihre Einstellungen als [Records](docs/PROTOCOL.md#records) entgegen, für die der aus ihren Meldungen gelernte Schlüsselstrom nicht reicht. Den Schlüssel dafür (Command Key) bekommt der Hub auf zwei Wegen.

**Ohne anderen Hub.** Der Hub ermittelt den Schlüssel in jeder neuen Sitzung selbst aus den Meldungen der Klappe. Den Fortschritt zeigen die Zeilen `KEYSEARCH …` im Log und **Schlüsselsuche** auf der Statusseite:

1. Er hört zu: Eine Statusmeldung und ein Durchgang (ein Tier, oder die Klappe öffnet sich ohne Chip) ergeben den grössten Teil des Schlüssels.
2. Dann fragt er bei jeder zweiten Anmeldung der Klappe ihren Speicher ab und probiert dabei die 256 möglichen Prüfsummen durch (höchstens rund 45 Minuten; geht eine Anfrage verloren, beginnt eine neue Runde).
3. Er liest den Speicher der Klappe, was die letzten Bytes ergibt. Im Log erscheint `Command key learnt for session …`.
4. Er stellt die Uhr der Klappe und prüft sie. Die Uhrzeit stimmt danach, das Datum in der Klappe eventuell nicht.

Die Abfragen ändern keine Einstellung der Klappe, nur ihre Uhr wird gestellt. Der Hub behält die Schlüssel der letzten 32 Sitzungen und verwendet sie wieder, wenn die Klappe zu einer davon zurückkehrt. In den [eigenen Tests](#stand-der-tests) war das nach jedem Batteriewechsel so, eine neue Suche war nicht nötig. Im Mithörmodus sendet diese Suche nichts.

**Von einem anderen Hub.** Der Hub lernt den Schlüssel auch aus Änderungen, die über einen anderen Hub gemacht werden:

1. **Mithören starten** drücken, dann den anderen Hub einstecken und warten, bis die Klappe mit ihm verbunden ist.
2. In dessen App den Verriegelungsmodus ein- oder zweimal ändern, zuletzt auf den gewünschten. Im Log erscheint `Command key learnt for session …`. Nach der **letzten** Änderung darauf warten, denn jederzeit kann eine neue Sitzung beginnen.
3. Den anderen Hub ausstecken, dann **Mithören beenden** drücken.

Auf der Statusseite steht unter **Hub** bei **Befehlsschlüssel** nun `bereit`. Statusseite und Home Assistant können dann:

* den Verriegelungsmodus **Unlocked**, **Keep In**, **Keep Out** und **Locked** setzen. Locked verhindert, dass Tiere von draussen hereinkommen; der Wert stammt von [PetHubLocal](https://github.com/plambrechtsen/pethublocal);
* den **Curfew des Hubs** einschalten, mit dem Modus `Ausgangssperre` in Home Assistant: Der Hub sendet zu den Zeiten seiner [Curfew-Fenster](#curfew) **Keep In** und **Unlocked**. Umgeschaltet wird darum nur, solange der Hub Strom hat und die Klappe hört. Eine misslungene Änderung wird erneut gesendet, wenn die Klappe nach 90 Sekunden nicht geantwortet hat. Ein anderer Verriegelungsmodus beendet den Curfew. Einen Curfew in die Klappe selbst zu schreiben, ist [experimentell](#curfew);
* die Rechte jedes Tiers setzen: **Unlocked**, **Indoor only**, **Keep Out** oder **Locked**, in der Liste **Recht** des Tiers auf der Statusseite oder in Home Assistant. Die Listen sind ausgegraut, bis die Klappe gemeldet hat, wo sie den Chip speichert. **Keep Out** lässt das Tier hinaus, aber nicht wieder herein; **Locked** sperrt beide Richtungen. Achte darauf, wo das Tier gerade ist, sonst wird es womöglich ausgesperrt.

Mit demselben Schlüssel liest der Hub aus den Meldungen die Richtung der [Durchgänge](#durchgaenge) und die Batteriespannung. Letztere sendet die Klappe selten (beobachtet: einmal in einer Nacht). Bis dahin, und auch ohne Schlüssel, stammt der Wert aus den regelmässigen Anmeldungen der Klappe, die ihn unverschlüsselt enthalten. Dieser Rohwert ist nicht bei jeder Klappe richtig umgerechnet (beobachtet: 6,02 V statt 5,55 V). Sobald eine Meldung die Spannung genannt hat, zeigt er darum nur noch, wie sie sich seither verändert.

<a id="chips-der-klappe"></a>

**Chips der Klappe.** Kurz nachdem sich die Klappe verbunden hat, liest der Hub ihren Speicher von selbst: nach einem Neustart, nach dem Mithören oder wenn sie nach zwei Minuten Stille zurückkehrt. Ebenso, sobald sie meldet, dass über ihre Taste ein Tier hinzugefügt wurde. **Chips der Klappe lesen** auf der Statusseite liest ihn jederzeit neu.

**Aus der Klappe entfernen** (bei jedem Tier unter **Name und Chip**) löscht dessen Chip aus dem Speicher der Klappe, wie es der offizielle Hub tut. Das Tier bleibt hier konfiguriert und wird über die Taste der Klappe wieder hinzugefügt. Der geschriebene Wert wurde aus Aufzeichnungen abgeleitet und an der Klappe bestätigt: Sie meldet das Entfernen, und das Tier wird wieder gelesen, wenn es über ihre Taste neu hinzugefügt wird.

**Uhr der Klappe stellen** sendet den Befehl, den der offizielle Hub nach einer Änderung von Zeitzone oder Curfew sendet: UTC, ohne Zeitzone. Ein Feld **Versatz** daneben verschiebt die Zeit um so viele Minuten (um zu sehen, ob die Uhr der Klappe folgt; mit 0 wieder richtigstellen). Die Statusseite zeigt auch die Zeit, die die Klappe in ihre letzte Meldung schreibt (UTC, mit dem Command Key gelesen). Dass der Befehl die Uhr stellt, wurde vorwärts und rückwärts geprüft.

* Die Klappe sendet ihre Speicherplätze einzeln: Das Auslesen dauert einige Minuten. Ein Verriegelungs- oder Rechtebefehl hat Vorrang, danach beginnt das Auslesen von vorn.
* Die Tiere erhalten die Rechte, die in der Klappe gespeichert sind, und ihre Listen werden bedienbar.
* Ein Chip, der zu keinem konfigurierten Tier gehört, wird in einem freien Platz **als neues Tier angelegt** (`Pet 5`, …), samt Entitäten in Home Assistant. Benannt wird es auf der Statusseite. Ein leerer Name vergisst das Tier dort; ist sein Chip noch in der Klappe, wird es beim nächsten Auslesen wieder angelegt.
* Ein Tier, dessen Chip nicht mehr in der Klappe ist, bleibt im Hub erhalten. Auf jeder Karte der Statusseite steht, ob das Tier **in der Klappe angelernt** ist. Bei **nicht angelernt** hat das letzte Auslesen seinen Chip nicht gefunden.

Zu beachten:

* Der Schlüssel gilt so lange wie die Sitzung der Klappe. Beginnt nach dem Entfernen der Batterien, einer neuen Kopplung oder an einem anderen Hub eine neue Sitzung, ermittelt der Hub ihn neu. Kehrt die Klappe zu einer früheren Sitzung zurück, nimmt er den behaltenen.
* Das alles wurde an wenigen Klappen erarbeitet: Prüfe an der Klappe, ob ein Befehl das Erwartete bewirkt.

<a id="befehl-aufzeichnen"></a>

#### Der tiefere Schlüssel für einen Curfew

Der [Command Key](#command-key) deckt einen Einstellbefehl nur bis zum 25. Byte ab. Das reicht für Verriegelungsmodus, Rechte eines Tiers oder Uhrzeit, aber nicht für einen Curfew in der Klappe selbst (dessen Record reicht bis Byte 60). Den Rest lernt der Hub auf zwei Wegen, jeweils nur für die laufende Sitzung:

* **Von selbst:** Ist der Command Key bereit, behält der Hub weiter reichende Befehle samt der Antwort der Klappe und deren Bestätigung und versucht, daraus den Schlüssel zu berechnen. Dazu im [Mithörmodus](#mithoeren) in der App des anderen Hubs **einen** Curfew senden. Die Zeile **Befehlsschlüssel** der Statusseite zeigt den Fortschritt (`zeichnet den Schlüssel der Ausgangssperre auf: … behalten`).
* **Aus bekannten Zeiten:** Unter **Diagnose** den Abschnitt **Schlüssel der Ausgangssperre ermitteln** öffnen, den tatsächlichen Curfew der Klappe eintippen (Beginn, Ende und «Aktiv» für jedes Fenster) und **Schlüssel ermitteln** drücken. Der Hub liest den Speicher der Klappe und leitet daraus den Schlüssel ab.

Das Ergebnis wird nicht gespeichert: Es geht wie jeder Sitzungsschlüssel mit der nächsten Sitzung verloren.

<a id="durchgaenge"></a>

#### Tiere bei einer Klappe mit langen Meldungen

Manche Klappen melden Durchgänge in [langen Meldungen](docs/PROTOCOL.md#long-reports). Der Abschnitt **Durchgänge** der Statusseite listet sie, neueste zuerst. Die Aktionen dort sind mit demselben Passwort geschützt wie die Konfiguration.

1. Die Tiere durch die Klappe gehen lassen. Der Hub findet heraus, wie ihre Chipnummern zu lesen sind, und bietet unter **Tiere** jeden unbekannten Chip mit seiner Nummer an: Namen eintippen und **Dieses Tier hinzufügen** drücken. Mit dem [Command Key](#command-key) genügt dafür ein Record ohne Chip, wie er auf die meisten Durchgänge folgt. Ohne ihn wartet der Hub, um den richtigen Schlüssel zu erkennen, auf Durchgänge zweier Tiere, deren Chips mit dem Code des eigenen Landes (Ländercode des WLANs) oder eines Herstellers beginnen, oder auf mehrere Durchgänge eines Tiers. Bei einem einzigen Tier genügt je ein Durchgang in jede Richtung: Den Record ohne Chip verraten dann seine Richtungsbytes, die immer gleich bleiben. Sie ergeben zugleich die Richtung aller Durchgänge. Records ohne Chip verschwinden aus der Liste, sobald sie erkannt sind.
2. Mit dem [Command Key](#command-key) der Sitzung, oder sobald der Record ohne Chip an seinen Richtungsbytes erkannt ist (Schritt 1), liest der Hub die Richtung selbst. Ein Tier, das nicht hindurchging, etwa weil es nur schaute, bleibt, wo es war. Als letztes Ereignis steht dann **ging nicht hinaus**, wenn die Klappe es innen gelesen hat, und **kam nicht herein**, wenn aussen. Ohne den Schlüssel in einer Zeile, die zu einem beobachteten Durchgang gehört, wählen, was das Tier getan hat, und **Setzen** drücken: **Es ging hinaus**, **Es kam herein** oder, wenn es nicht hindurchging, **Es ging nicht hinaus** (innen gelesen) bzw. **Es kam nicht herein** (aussen gelesen). Die übrigen Werte werden abgeleitet, und die Liste erscheint nicht mehr.
3. Die folgenden Durchgänge aktualisieren Aufenthaltsort und letztes Ereignis auf der Weboberfläche und in Home Assistant.

Eine Zeile mit **Record 2** (zweites Ereignis einer Meldung) war bisher immer ein Record ohne Chip. Mit dem Command Key blendet der Hub sie aus, sobald derselbe auf Durchgänge zweier verschiedener Tiere gefolgt ist; bis dahin steht dort **Unbekannter Chip**. Sollte einer doch ein Tier nennen, hat er eigene Richtungswerte, an die der Command Key nicht heranreicht: Auch dafür die Richtung einmal angeben. Nach einer neuen Kopplung werden die Tiere von selbst wiedererkannt; nur die Richtungen müssen erneut angegeben oder der Command Key neu aufgezeichnet werden.

* Jede Zeile der Liste wird auch [über MQTT veröffentlicht](MQTT_HOME_ASSISTANT.md#events-and-debug), ob ihr Chip nun zu einem Tier gehört oder nicht.
* Wurde die Richtung von Hand angegeben, kann ein Tier, das nur durch die Klappe schaut, als hinausgegangen gemeldet werden. [Den Aufenthaltsort setzen](MQTT_HOME_ASSISTANT.md#positions) korrigiert das.
* Als Zeit eines Durchgangs gilt der Empfang durch den Hub. Durchgänge, die die Klappe während eines Ausfalls des Hubs gespeichert hat, erhalten also die Zeit der Wiederverbindung.

## Home Assistant und MQTT

Ist MQTT konfiguriert, erscheint der Hub über MQTT Discovery in Home Assistant: als Gerät **SureFlap Katzenklappe** (Verriegelungsmodus, Curfew, Batterie, Signalstärke und letztes Ereignis) und mit einem Gerät pro Tier, das dessen Namen trägt: Aufenthaltsort, Name, Einstellung des Aufenthaltsorts und bei einer [Klappe mit Records](#command-key) das Recht. Die Tiere sind von 1 bis 8 nummeriert (der Chipplatz einer registerbasierten Klappe). Beim Umbenennen bleiben Gerät, Entitäten und Verlauf darum erhalten.

Auf der Statusseite wird jedes Tier in seiner Karte unter **Tiere**, **Name und Chip**, benannt. Ein leerer Name vergisst das Tier samt Chip und Aufenthaltsort. Hat ein Tier eine andere Tür benutzt, dort mit **Drinnen** / **Draussen** oder in Home Assistant den Aufenthaltsort setzen.

Topics, Nutzdaten, Entitäten und Befehle beschreibt [`MQTT_HOME_ASSISTANT.md`](MQTT_HOME_ASSISTANT.md) (englisch). Ein Beispiel für einen Dashboard-Abschnitt und optionale Automationen liegen in [`homeassistant/`](homeassistant/README.md).

---

<a id="updates-ueber-wlan"></a>

## Updates über WLAN (OTA)

Die Firmware spricht das ArduinoOTA-Protokoll (UDP 3232, per mDNS angekündigt). Nach der ersten Installation über USB im Projektordner:

```powershell
$env:OTA_PASSWORD = "das auf dem Hub gesetzte Passwort"
pio run -e esp32c5_ota -t upload                              # an unsure-hub.local
pio run -e esp32c5_ota -t upload --upload-port 192.168.1.42   # oder per IP-Adresse
pio run -e esp32c5_ota -t uploadfs                            # Webseiten, wenn sich data/ geändert hat
```

* Firmware und Webseiten sind zwei getrennte Updates: Haben sich beide geändert, beide übertragen, damit sie zueinander passen.
* Solange kein OTA-Passwort gesetzt ist, werden Updates abgelehnt.
* Die Firmware (nicht die Webseiten) lässt sich auch im Browser einspielen: **Firmware aktualisieren** auf der Konfigurationsseite, mit dem Image der Anwendung (`firmware.bin`, wie an `0x20000` geflasht), nicht mit dem zusammengefügten Image.
* Der Hub baut eine TCP-Verbindung zurück zum Computer auf: Python in der Firewall zulassen.
* `espota` kann Erfolg melden, obwohl der Hub das Image abgelehnt hat. Eine Zeile `Unexpected response from device: 'ERROR: ...'` bedeutet, dass das Update misslungen ist und die bisherige Firmware weiterläuft.
* Eine neue Firmware wird automatisch zurückgenommen, wenn sie neu startet, bevor sie 20 Sekunden mit WLAN-Verbindung gelaufen ist.

---

## Uhr der Klappe

Eine Klappe [mit Records](#command-key) sendet nach bisheriger Beobachtung nie die Meldungen, aus denen der Schlüssel ihrer Uhr gelernt wird. Der Hub stellt ihre Uhr darum nicht laufend, sondern mit dem Command Key: nachdem er ihn ermittelt hat und wenn die Uhr nach einem Batteriewechsel neu startet. Von Hand geht es mit **Uhr der Klappe stellen** unter **Diagnose**.

Bei den übrigen stellt der Hub die Uhr selbst nach NTP (Register `34` und `35`, Ortszeit der konfigurierten Zeitzone):

* nach jedem Neustart des Hubs,
* einmal täglich, um Abweichungen zu korrigieren,
* bei der Umstellung auf Sommer- oder Winterzeit,
* wenn eine Meldung der Klappe eine falsche Stunde zeigt (höchstens einmal pro Stunde).

Unbeaufsichtigtes Schreiben mit falschem Schlüssel würde die Uhr und damit den Curfew verfälschen. Der Hub schreibt darum erst, wenn die stündlichen Meldungen jede mögliche Stundenabweichung ausgeschlossen haben. Das dauert nach dem Koppeln **bis zu 9 Stunden**. Die Prüfung über gerade und ungerade Stunden, die Verriegelungsbefehle freigibt, ist schwächer: Gerade Abweichungen (z. B. eine um 2 Stunden falsche Zeitzone) erkennt sie nicht. Passt der Schlüssel später nicht mehr, wird er verworfen. Die Statusseite zeigt den Stand des Abgleichs.

> [!NOTE]
> Der Sitzungsschlüssel wird aus dem Vergleich der Uhr der Klappe mit der Zeit des Hubs gelernt. Eine Klappe, die beim Koppeln **schon um eine Stunde oder mehr falsch geht** (z. B. nach einem Batteriewechsel), lässt sich darum erst abgleichen, wenn beide wieder übereinstimmen.

---

<a id="curfew"></a>

## Curfew (Ausgangssperre)

### Klappen mit Records

Hier gibt es zwei getrennte Curfews. **Keiner davon ist bisher eine bewährte Rückfallebene: Prüfe an der Klappe, was sie tatsächlich tut.**

* **Curfew des Hubs (experimentell).** Eingeschaltet wird er auf der Karte **Ausgangssperre** der Statusseite oder in Home Assistant mit dem Modus `Ausgangssperre`. Dann sendet der Hub selbst **Keep In** und **Unlocked**, in bis zu vier Zeitfenstern, auf derselben Karte oder in Home Assistant als `text.catflap_curfew_window_1` bis `text.catflap_curfew_window_4`, im Format `HH:MM-HH:MM` (in Home Assistant darf das erste nicht leer sein, die anderen schon; ein Fenster darf über Mitternacht gehen). Das funktioniert nur, solange der Hub Strom hat und die Klappe hört: Fällt er aus, bleibt die Klappe im letzten Modus.
* **Curfew im Speicher der Klappe, über die Statusseite (experimentell).** Der Abschnitt **Ausgangssperre in der Klappe** unter **Diagnose** liest die vier Fenster der Klappe (**Aus der Klappe lesen**) und schreibt sie (**In die Klappe schreiben**). Nötig sind der Command Key und, damit ein Fenster als `geprüft` gilt, der [tiefere Schlüssel](#befehl-aufzeichnen). Ein Fenster mit `geraten` kann die Klappe ablehnen oder zu einer anderen Zeit anwenden. Beim letzten dokumentierten Test (2026-12-16, siehe [`docs/PROTOCOL.md`](docs/PROTOCOL.md)) bestätigte die Klappe einen solchen Schreibbefehl im Mithörmodus bei eingestecktem offiziellem Hub, im Normalbetrieb aber **nie einen von diesem Hub erzeugten**. Auch zwei weitere Versuche am 2026-12-30 blieben ohne Bestätigung, die Zeiten in der Klappe änderten sich nicht. Verlass dich nur darauf, wenn die Seite das Geschriebene nach dem Zurücklesen bestätigt.

### Registerbasierte Klappen

Diese Klappen führen ihren eigenen Curfew in den Registern `519–523`. **Zeiten speichern** neben **Ausgangssperre** schreibt die Zeiten in die Klappe (Register `520–523`), sobald der Sitzungsschlüssel geprüft ist: eines pro Meldung, also in rund einer halben Minute. **Ausgangssperre einschalten** schreibt sie ebenfalls, schaltet den Curfew der Klappe ein (Register `519`) und wählt den Modus `Curfew`. Der Curfew-Sensor zeigt diese Zeiten. Der selbst gelernte Schlüssel deckt nicht das ganze Curfew-Register ab, darum liest der Hub die Zeiten der Klappe nicht zurück. Ob die Klappe gerade sperrt, stammt aus ihrer stündlichen Curfew-Meldung, sobald eine empfangen wurde.

### Empfohlene Einrichtung (registerbasierte Klappen): Curfew in der Klappe, Steuerung über HA

1. Auf der Statusseite die täglichen Zeiten setzen und **Ausgangssperre einschalten** drücken (siehe oben).
2. Die Klappe im Modus **Curfew** lassen: Sie sperrt und entsperrt selbstständig, auch wenn Netzwerk oder Home Assistant ausfallen.
3. `select.catflap_lock_mode` in Home Assistant für Ausnahmen verwenden (`Nur hinein` vor dem Tierarztbesuch, `Entriegelt`, um ein Tier kurz hinauszulassen).
4. Die Sicherheitsautomation in [`homeassistant/packages/sureflap_local.yaml`](homeassistant/packages/sureflap_local.yaml) einschalten. Ein versehentliches `Entriegelt` springt damit zu Beginn des Curfews wieder auf `Ausgangssperre`.

---

## Fehlersuche

Der Hub veröffentlicht die Meldungen seiner Protokollauswertung im MQTT-Topic `sureflap/debug` und gibt sie auf der seriellen USB-Konsole aus. Das **Log** (unter **Diagnose**) der Statusseite zeigt sie ebenfalls, zusammen mit den Funkpaketen.

* **WLAN-Passwort vertippt oder Hub nicht erreichbar:** Nach 3 Versuchen zu 90 Sekunden ohne WLAN (rund 5 Minuten) öffnet er den Zugangspunkt `SureFlap-hub` wieder für 5 Minuten, damit sich die Zugangsdaten am Handy korrigieren lassen.
* **Klappe verbindet sich nicht:** prüfen, ob der bisherige Hub ausgesteckt ist, dann das **Log** (unter **Diagnose**) der Statusseite lesen:
  * kein Paket empfangen: den ESP32 näher an die Klappe bringen und einmal ihre Einstelltaste drücken (das grüne Licht zeigt den Verbindungsmodus);
  * nur `beaconreq` oder wiederholtes `start`, während die misslungenen Sendungen zunehmen: Die Klappe hört die Antworten vermutlich nicht; den ESP32 näher heranbringen.
* **OTA-Passwort vergessen:** den Flash über USB löschen (`pio run -t erase`, danach `pio run -t upload` und `pio run -t uploadfs`) und den Hub neu konfigurieren. Alle Einstellungen und der Zustand der Klappe gehen verloren.
* **Auf Werkseinstellungen zurücksetzen über WLAN:** `factory reset` in eine Textdatei schreiben und sie als Dateisystem-Image mit dem OTA-Passwort senden: `python espota.py -i <Adresse des Hubs> -a <OTA-Passwort> -s -f reset.txt` (`espota.py` liegt in `.pio/packages/framework-arduinoespressif32/tools`). Der Hub löscht alle Einstellungen und den Zustand der Klappe samt Command Key und startet wie beim ersten Mal mit dem Zugangspunkt `SureFlap-hub`.
* **Befehle scheitern mit der Aufforderung, den Schlüssel im Mithörmodus aufzuzeichnen:** Eine Klappe mit Records hat noch keinen Command Key oder eine neue Sitzung begonnen (Kopplung, anderer Hub). **Schlüsselsuche** auf der Statusseite zeigt, wie weit der Hub mit dem [Ermitteln](#command-key) ist; im Mithörmodus lässt er sich auch aufzeichnen.
* **Verriegelungsbefehle scheitern mit `waiting for key verification`, oder im Log steht `Holding key`:** Das ist Absicht. Der Hub bestätigt erst die Uhr der Klappe über eine gerade und eine ungerade Stunde, bevor er schreibt, damit eine falsche Zeitzone oder abweichende Uhr nie die Verriegelung umstellt. Zeitzone und Uhrzeit des Hubs prüfen und ob die Uhr der Klappe beim Koppeln damit übereinstimmte.
* **HA bestätigt die Verriegelung, aber die Stifte bewegen sich nicht:** Das Drehrad der Klappe muss auf **Position 1 (Unlocked)** stehen; andere Stellungen haben Vorrang vor Funkbefehlen. Auch die Batteriespannung prüfen (unter `4.9 V` kann der Motor stehen bleiben).
* **Eintritte werden erkannt, Austritte nie:** Manche Connect-Geräte senden `0x61` für Eintritte und für Austritte in normalem Tempo (`0x40` für Hineinschauen, `reg 621` nur für schnelle Austritte ohne Chip). Auf der Konfigurationsseite **Bei jeder Eintrittsmeldung zwischen drinnen und draussen wechseln** ankreuzen: `0x61` wechselt dann im entriegelten Zustand zwischen drinnen und draussen und gilt bei Curfew / Keep In / Locked immer als drinnen. Von Hand korrigieren mit `select.catflap_pet_<slot>_location`.
* **Doppelte Sensoren mit `_2` in Home Assistant:** prüfen, dass keine andere Bridge auf demselben Broker veröffentlicht, die veralteten Entitäten entfernen (**Einstellungen → Geräte & Dienste → Entitäten**) und den Hub neu starten.
* **Curfew oder Uhr funktionieren nach einem Batteriewechsel nicht mehr:** Das Entfernen der Batterien setzt die Uhr der Klappe zurück, bei registerbasierten Klappen auch den Curfew. [Die Curfew-Zeiten neu schreiben](#curfew); zur Uhr siehe den Hinweis unter [Uhr der Klappe](#uhr-der-klappe). Bei einer Klappe mit Records stellt der Hub die Uhr selbst, sobald er den [Command Key](#command-key) der Sitzung hat.

---

<a id="zurueck-zum-offiziellen-hub"></a>

## Zurück zum offiziellen SureFlap-Hub

Die gelernten Mikrochips der Tiere sind in der Klappe selbst gespeichert, der Wechsel zurück dauert darum weniger als eine Minute:

1. Den ESP32-C5 ausstecken oder ausschalten (zwingend, wenn er die Adresse des offiziellen Hubs benutzt).
2. Den offiziellen SureFlap-Hub einstecken und warten, bis seine Ohren dauerhaft grün leuchten.
3. Die Kopplungstaste (Zahnrad) der Klappe drücken oder die Batterien kurz entfernen, damit sie sich wieder am offiziellen Hub anmeldet.

---

## Protokoll

[`docs/PROTOCOL.md`](docs/PROTOCOL.md) (englisch) beschreibt den Verbindungsaufbau über IEEE 802.15.4 / MiWi, das Lernen des XOR-Schlüsselstroms, die allgemeine Prüfsummenregel (`XOR(plain[4..L-1]) == 0x2C`) und die Register.

## Entwicklung

Die Webseiten liegen in `data/` (HTML, CSS und JavaScript). Sie sind nicht Teil der Firmware, sondern liegen auf einer eigenen SPIFFS-Partition (`storage` in `partitions.csv`) und werden mit `pio run -t uploadfs` geschrieben. Eine Änderung daran braucht darum keine neue Firmware. Platzhalter der Form `{{NAME}}` ersetzt `src/web_ui.c`; die Statusseite liest `/api/status` und, solange ihr Log offen ist, `/api/log`. Dieses Log hält die letzten Zeilen im Speicher (`src/debug_log.c`). Es ist ohne Passwort lesbar, darum darf keine Zeile einen Schlüssel enthalten. Die englischen Texte zu den deutschen Seiten und Meldungen stehen in `data/lang.js`, die der Statusseite nebeneinander in `data/app.js`. Eine neue Webdatei braucht eine Route in `src/web_ui.c`.

Die Protokolllogik (`src/flap.c`), die Records (`src/record.c`), das Lesen der Pakete im Mithörmodus (`src/listen.c`), das Aufzeichnen eines Befehls (`src/capture.c`), der Rohmitschnitt (`src/rawdump.c`), die Signalstärke (`src/rssi.c`), die Schlüsselsuche (in `src/flap.c`) und die deutschen Texte für Home Assistant (`src/ha_text.c`) werden auf dem Computer getestet:

```bash
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/flap.c src/record.c test/test_flap.c -lm -o test_flap && ./test_flap
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/record.c test/test_record.c -o test_record && ./test_record
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/listen.c test/test_listen.c -o test_listen && ./test_listen
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/capture.c test/test_capture.c -o test_capture && ./test_capture
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/rawdump.c test/test_rawdump.c -o test_rawdump && ./test_rawdump
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/rssi.c test/test_rssi.c -o test_rssi && ./test_rssi
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/flap.c src/record.c test/test_keysearch.c -lm -o test_keysearch && ./test_keysearch
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/ha_text.c src/flap.c src/record.c test/test_ha_text.c -lm -o test_ha_text && ./test_ha_text
```

## Projektaufbau

| Pfad | Inhalt |
| --- | --- |
| `src/main.c` | Einstiegspunkt: Funk 802.15.4 und WLAN |
| `src/flap.c`, `src/flap.h` | Protokollauswertung und Zustand der Tiere, in reinem C |
| `src/listen.c`, `src/listen.h` | Mithörmodus: Pakete der Klappe und eines anderen Hubs unterscheiden, in reinem C |
| `src/record.c`, `src/record.h` | Records mancher Klappen: Einstellbefehle und der Schlüssel dafür, in reinem C |
| `src/capture.c`, `src/capture.h` | Aufzeichnung eines vollständigen Befehls eines anderen Hubs, in reinem C |
| `src/rawdump.c`, `src/rawdump.h` | Rohmitschnitt der letzten Pakete eines anderen Hubs, in reinem C |
| `src/rssi.c`, `src/rssi.h` | Signalstärke der Klappe, in reinem C |
| `src/ha_text.c`, `src/ha_text.h` | deutsche Texte für Home Assistant |
| `src/bridge.c` | MQTT, Discovery für Home Assistant, Zeit und gespeicherter Zustand der Klappe |
| `src/web_ui.c`, `src/captive_dns.c` | Weboberfläche, Anmeldeseite des Einrichtungs-WLANs |
| `src/hub_config.c` | im Flash gespeicherte Konfiguration |
| `src/ota.c` | Updates nach dem ArduinoOTA-Protokoll |
| `src/debug_log.c`, `src/status_led.c` | Log der Statusseite, Status-LED |
| `data/` | Weboberfläche, auf eigener SPIFFS-Partition |
| `test/` | Tests der reinen C-Module, laufen auf dem Computer |
| `homeassistant/` | Dashboard-Abschnitt und Automationen mit Installationshinweisen |
| `MQTT_HOME_ASSISTANT.md` | MQTT-Topics, Entitäten und Befehle für Home Assistant |
| `docs/PROTOCOL.md` | Protokollreferenz |
| `docs/images/` | Bilder der Weboberfläche, mit erfundenen Angaben |
| `platformio.ini`, `CMakeLists.txt`, `sdkconfig.defaults`, `partitions.csv` | Build und Flash-Aufteilung, für PlatformIO und ESP-IDF |

## Dank und Lizenz

Die Registerdefinitionen bauen auf dem Reverse Engineering der [PetHubLocal](https://github.com/plambrechtsen/pethublocal)-Community auf. Veröffentlicht unter der [MIT-Lizenz](LICENSE).
