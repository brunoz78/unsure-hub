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

## Inhalt

- [Weboberfläche](#weboberflaeche)
- [Funktionen](#funktionen)
- [Hardware](#hardware)
- [Stand der Tests](#stand-der-tests)
- [Installation](#installation)
- [Home Assistant und MQTT](#home-assistant-und-mqtt)
- [Updates über WLAN](#updates-ueber-wlan)
- [Uhr der Klappe](#uhr-der-klappe)
- [Ausgangssperre](#curfew)
- [Fehlersuche](#fehlersuche)
- [Zurück zum offiziellen Hub](#zurueck-zum-offiziellen-hub)
- [Protokoll](#protokoll)
- [Entwicklung](#entwicklung)
- [Projektaufbau](#projektaufbau)

<a id="weboberflaeche"></a>

## Weboberfläche

Der Hub bringt seine eigene Webseite mit, auf Deutsch und Englisch. Namen, Chipnummern, Zeiten und Netzwerkangaben in den Bildern sind erfunden.

<p align="center">
  <img src="docs/images/status-de.png" width="620" alt="Übersicht mit Verriegelung, Katzen, Ausgangssperre, Batterie, Signal der Klappe, WLAN-Signal und Durchgängen">
</p>

Oben steht, ob die Klappe und MQTT verbunden sind. Hört der Hub 30 Sekunden lang nichts von der Klappe, wechselt die Anzeige auf «Klappe nicht verbunden».

Im Menü links stehen **Übersicht**, **Katzen verwalten**, **Einstellungen**, **Diagnose** und der Neustart, dazu die Sprache, die Darstellung und die Version. Am Handy öffnet es sich über den Knopf oben links.

Unter **Katzen** steht zu jeder Katze, ob sie drinnen oder draussen ist. Stimmt es nicht, lässt es sich hier antippen und korrigieren. Mit dem Schalter **Nur Wohnung** kommt die Katze herein, aber nicht mehr hinaus. **Ausgangssperre** enthält die vier [Zeitfenster](#curfew), **Durchgänge** listet, wer wann durch die Klappe ging.

<p align="center">
  <img src="docs/images/phone-de.png" width="260" alt="Statusseite auf dem Handy, helle Darstellung">
  &nbsp;
  <img src="docs/images/phone-dark-de.png" width="260" alt="Statusseite auf dem Handy, dunkle Darstellung">
</p>

Die Darstellung folgt dem Gerät oder wird im Menü gewählt: **Hell**, **Dunkel**, **Bunt** oder **Auto**. Jeder Browser merkt sich seine Wahl. Bevor der Hub die Katzen ein- oder aussperrt oder die Klappe beidseitig sperrt, fragt die Seite nach. Eine Änderung wird als laufend angezeigt, bis die Klappe sie bestätigt hat.

Einstellungen für WLAN, MQTT, Klappe und Uhr:

<p align="center">
  <img src="docs/images/config-de.png" width="620" alt="Einstellungen für WLAN und MQTT">
</p>

## Funktionen

* **Lokale Steuerung in beide Richtungen:** Der Verriegelungsmodus (**Unlocked**, **Keep In**, **Keep Out**, **Locked**) lässt sich direkt in Home Assistant setzen.
* **MQTT Discovery für Home Assistant:** ein Gerät **SureFlap Katzenklappe** mit Batterie, Signalstärke und Auswahlliste für den Verriegelungsmodus, dazu ein Gerät pro Katze mit Aufenthaltsort, einer Liste, um ihn zu korrigieren, und bei Klappen mit Records dem Schalter **Nur Wohnung**. Weder HA-Token noch YAML nötig.
* **[Ausgangssperre](#curfew) in der Klappe:** vier Zeitfenster mit eigenem Schalter, in der Klappe selbst gespeichert.
* **Automatische Uhr (registerbasierte Klappen):** Der Hub hält die Uhr der Klappe auf NTP-Zeit.
* **Katzen und Messwerte in Echtzeit:** drinnen/draussen pro Katze (mit wählbarem Umschaltmodus für Pet Door Connect-Geräte, die `0x61` für Eintritte und für Austritte in normalem Tempo senden), Erkennung von `0x40` (Katze hat nur hineingeschaut, `looked in`), letztes Ereignis, Signalstärke der Klappe, Batteriespannung und -prozent (gerechnet für die auf der Konfigurationsseite gewählten Zellen: Alkaline oder 4 bzw. 5 NiMH-Akkus) und Uhr der Klappe.
* **Durchgänge aus langen Meldungen:** [Katzen werden an ihrer Chipnummer erkannt](#durchgaenge). Die Richtung wird mit dem [Command Key](#command-key) gelesen oder einmal auf der Statusseite angegeben.
* **Selbstlernender Sitzungsschlüssel:** Der Hub ermittelt den XOR-Schlüsselstrom jeder Sitzung beim Koppeln und prüft ihn gegen die NTP-Zeit, bevor er ein Register schreibt.
* **WLAN und 802.15.4 auf einem Chip:** Der ESP32-C5 hat nur ein Funkteil. Es wird über die Koexistenzsteuerung von ESP-IDF und den Schlafmodus des WLAN-Modems geteilt. Der Hub verbindet sich nur über 5 GHz.
* **Übernahme von einem bisherigen Hub:** Mit dessen Funkadresse spricht die Klappe weiter mit «ihrem» Hub, ohne neu zu koppeln. Mit jeder anderen Adresse (standardmässig der aus der MAC des ESP32 gebildeten) koppelt sie neu, sobald ihre Taste gedrückt oder die Batterien wieder eingesetzt werden.
* **Status-LED:** die RGB-LED auf dem Board. Grün: Klappe verbunden. Violett: verbunden, und eine Katze ist draussen. Orange blinkend: Hub wartet auf sie. Blau: [Mithörmodus](#mithoeren). Rot blinkend: kein WLAN.
* **Mithörmodus:** Auf der Statusseite einschaltbar. Der Hub bleibt stumm und [protokolliert den Austausch der Klappe mit einem anderen Hub](#mithoeren).
* **Klappen mit «Records»:** Mit einem Schlüssel, den der Hub [der Klappe vergibt, selbst ermittelt oder im Mithörmodus lernt](#command-key), lassen sich Verriegelungsmodus und die Rechte jeder Katze in Home Assistant oder auf der Weboberfläche setzen, Durchgänge verfolgen und die Batterie der Klappe ablesen. Beim Verbinden [liest der Hub die Chips der Klappe](#chips-der-klappe).
* **Weboberfläche und Updates über WLAN:** Statusseite mit Funkprotokoll, Konfigurationsseite und Updates nach dem ArduinoOTA-Protokoll. Die Oberfläche gibt es auf Deutsch und Englisch, umschaltbar im Menü (jeder Browser merkt sich seine Wahl). Die Texte in Home Assistant sind deutsch oder englisch, je nach **Sprache in Home Assistant** in den Einstellungen des Hubs. In den MQTT-Topics, in der API und im Log bleiben die englischen Namen: **Unlocked** heisst auf der deutschen Statusseite und in Home Assistant auf Deutsch «Entsperrt» (als Recht einer Katze «Frei»), **Keep In** «Katzen eingesperrt», **Keep Out** «Katzen ausgesperrt» (als Recht «Nur hinaus»), **Locked** «Beidseitig gesperrt» (als Recht «Gesperrt»), **Indoor only** «Nur Wohnung» und **Curfew** «Ausgangssperre».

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

Geprüft ab dem 30.12.2026 mit dem FireBeetle 2 ESP32-C5 und einer Klappe mit Records, ohne offiziellen Hub:

| Funktion | Ergebnis |
| --- | --- |
| Klappe mit der eigenen Adresse des Hubs koppeln | funktioniert |
| [Command Key](#command-key) ohne offiziellen Hub ermitteln | funktioniert |
| Schlüssel nach einem Batteriewechsel | Nach vier Wechseln meldete sich die Klappe immer mit derselben Sitzung. Der gespeicherte Schlüssel galt weiter, auch nach einem gleichzeitigen Stromausfall von Hub und Klappe. |
| Zurücksetzen der Klappe (Zahnrad rund 10 Sekunden drücken) | löscht die Katzen und die Zeiten der Ausgangssperre in der Klappe, Sitzung und Schlüssel blieben erhalten |
| Katzen danach neu anlernen | funktioniert, der Hub erkennt sie wieder und zeigt sie als angelernt |
| Uhr der Klappe nach einem Batteriewechsel | wird automatisch neu gestellt |
| **Entsperren** und **Beidseitig sperren** | mit einer Katze an der Klappe bestätigt |
| Schlüssel für Befehle, den der Hub von sich aus vergibt | nach **Schlüssel neu suchen** bestätigt (02.01.2027); an einer Klappe, die der Hub noch nie gesehen hat, noch nicht geprüft |
| Chips lesen, Katzen erkennen | funktioniert, auch wenn die Katze nicht hindurchgeht |
| Home Assistant über MQTT | Anzeige sowie Umschalten auf **Beidseitig gesperrt** und **Entsperrt** bestätigt |
| Signalstärke der Klappe, auf der Statusseite und in Home Assistant | funktioniert |
| WLAN-Signal des Hubs, auf der Statusseite und in Home Assistant | funktioniert |
| Durchgang hinein und hinaus | funktioniert (31.12.2026) |
| **Nur Wohnung** für eine einzelne Katze | an der Klappe mit dem Chip einer Katze geprüft (2027-01-01) |
| **Katzen einsperren**, **Katzen aussperren**, übrige Rechte einzelner Katzen | von der Klappe bestätigt (31.12.2026), die Wirkung mit einer Katze noch nicht geprüft |
| Ausgangssperre | Zeiten lesen und in der Klappe speichern bestätigt, und mit einem kurzen Fenster an einer Klappe geprüft, dass sie zur Sperrzeit sperrt (2027-01-01, [mehr](#curfew)) |

> [!WARNING]
> **Sicherheit der Katzen und Haftungsausschluss:** Dies ist ein unabhängiges, per Reverse Engineering entstandenes Open-Source-Projekt. Es steht **in keiner Verbindung zu Sure Petcare / SureFlap** und wird von dort weder unterstützt noch empfohlen (alle Produktnamen und Marken gehören ihren Inhabern). Softwarefehler, Funkstörungen oder Stromausfall können dazu führen, dass die Klappe eine Katze unerwartet ein- oder aussperrt. Prüfe das Verhalten der Verriegelung gründlich, bevor du dich darauf verlässt, kontrolliere auch die [Ausgangssperre](#curfew) an deiner Klappe, und verlass dich für das Wohl deiner Katze nie allein auf dieses Projekt.

---

## Installation

### 1. ESP32-C5 über USB flashen

Es braucht das Board, ein USB-Datenkabel (kein reines Ladekabel) und einen Computer mit [Python](https://www.python.org/).

1. [`sureflap_hub_merged.bin`](https://github.com/brunoz78/unsure-hub/releases/latest/download/sureflap_hub_merged.bin) der [neuesten Version](https://github.com/brunoz78/unsure-hub/releases/latest) herunterladen.
2. Das Board per USB anschliessen.
3. Im Ordner der Datei ausführen (`COM3` durch den eigenen Anschluss ersetzen):

   ```bash
   python -m pip install esptool
   python -m esptool --chip esp32c5 --port COM3 write-flash 0x0 sureflap_hub_merged.bin
   ```

Die Datei enthält Firmware und Webseiten. Sie **löscht vorhandene Einstellungen**; einen eingerichteten Hub darum [über WLAN aktualisieren](#updates-über-wlan-ota). Wer die Firmware selbst bauen will, findet das unter [Entwicklung](#selbst-bauen).

### 2. Hub konfigurieren

1. Mit dem offenen WLAN **`SureFlap-hub`** (2,4 GHz) verbinden. Die Konfigurationsseite sollte sich von selbst öffnen, sonst **`http://192.168.4.1/`** aufrufen.
2. WLAN (ein 5-GHz-Netz), Ländercode, MQTT-Server und Zugangsdaten, Zeitzone und ein **OTA-Passwort** eintragen und speichern. Die Katzen werden unter **Katzen verwalten** benannt, sobald die Klappe sie gemeldet hat.

Danach ist die Seite des Hubs unter **`http://unsure-hub.local/`** (oder seiner IP-Adresse) erreichbar: Status, **Einstellungen** (`/config`) und Neustart. Alle Seiten verlangen eine Anmeldung mit dem OTA-Passwort. Sie gilt, bis der Browser geschlossen wird, höchstens einen Tag, mit **Angemeldet bleiben** 90 Tage. **Abmelden** steht im Menü, und ein neues OTA-Passwort meldet alle Geräte ab. Ohne Anmeldung ist nur die Version unter `/api/version` lesbar. Die Einstellungen liegen im NVS-Flash und bleiben bei Updates erhalten.

* **Zeitzone:** eine POSIX-TZ-Angabe (Standard `CET-1CEST,M3.5.0,M10.5.0/3`, Mitteleuropa; Grossbritannien: `GMT0BST,M3.5.0/1,M10.5.0`). Sie muss zur Uhr der Klappe passen. Eine Klappe, die vorher an einem offiziellen Hub hing, führt ihre Uhr in UTC: dann `UTC0` verwenden (Zeiten und Curfew sind dann ebenfalls in UTC).

### 3. Katzenklappe verbinden

Unter **Diagnose** das **Log** ansehen, um die Verbindung zu verfolgen. Der Funk startet etwa 10 Sekunden nach der WLAN-Verbindung (`started 802.15.4 on ch 15 PAN 0x3421`), dann:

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

1. Unter **Diagnose** **Mithören starten** drücken: Der ESP32 protokolliert die Funkpakete und beantwortet keine.
2. Den bisherigen Hub einstecken und warten, bis die Klappe mit ihm verbunden ist (nötigenfalls die Einstelltaste der Klappe drücken).
3. In der Karte **Mithörmodus** erscheinen die Klappe und dieser Hub mit ihren Adressen.
4. **Den bisherigen Hub ausstecken.**
5. Bei diesem Hub **Diese Adresse verwenden** drücken: Dieser Hub hat nun die Adresse des bisherigen und behält sie über Neustarts (**Neu bilden** kehrt zur Adresse aus der MAC des Chips zurück). Auf der Konfigurationsseite gibt es dafür kein Feld.
6. **Mithören beenden** drücken.
7. Die Klappe sucht ihren Hub von selbst, in Schüben im Abstand von etwa einer Minute.

#### Mit der eigenen Adresse des ESP32 koppeln

Alle anderen Hubs ausstecken, dann die Einstelltaste (Zahnrad) der Klappe drücken (oder die Batterien kurz entfernen, falls sie mit keinem anderen Hub gekoppelt ist). Dieser Weg ist an einer Klappe mit Records [bestätigt](#stand-der-tests). Bleibt es bei `beaconreq`, die Übernahme verwenden.

Beobachtet an einer Klappe mit Records, die der Adresse eines offiziellen Hubs folgte (2026-12-09). **Neu bilden** hatte dem Hub die Adresse aus seiner eigenen MAC gegeben, der offizielle Hub war ausgesteckt und blieb es:

* Die Klappe folgte nicht von selbst: Ihre Pakete an die alte Adresse verwarf das Funkteil, und in den 9 beobachteten Minuten sendete sie sonst nichts.
* Nach dem Druck auf ihre Taste sendete sie `beaconreq`, `assoc` und `start` und meldete sich danach wieder alle 5 s.
* **Sitzung und früher gelernter Command Key blieben erhalten:** Der Hub sendete die Nachricht `0e` damals nicht, mit der der offizielle Hub eine Sitzung eröffnet. Der Speicher der Klappe liess sich mit diesem Schlüssel lesen (die vier Chips mit ihren Rechten). Zuvor hatte die Klappe eine Weile einen Record ihres Verriegelungsmodus wiederholt, statt zu antworten; das Log zeigt das als `answer not understood`. Das erste Auslesen endete nach 30 Minuten, ein zweites sofort.
* Die Taste der Klappe startet auch das Hinzufügen einer Katze. Der Hub liest das als `a pet was added at the flap`.

Der Schlüssel hängt also an der Sitzung der Klappe und nach bisheriger Beobachtung nicht an der Funkadresse. Eine neue Sitzung (etwa durch einen anderen Hub, der eine eröffnet) verlangt aber einen neuen Schlüssel, den der Hub [selbst ermittelt](#command-key) oder im [Mithörmodus](#mithoeren) lernt. Kehrt man zur Adresse des anderen Hubs zurück, bevor sich die Klappe neu angemeldet hat, folgt sie wieder mit derselben Sitzung.

<a id="mithoeren"></a>

#### Mithörmodus

**Mithören starten** unter **Diagnose** macht den ESP32 zum Beobachter der Klappe und eines anderen Hubs, etwa um zu untersuchen, was diese Firmware noch nicht sendet.

* Es wird nichts gesendet, nicht einmal Empfangsbestätigungen. Der andere Hub darf darum dieselbe Funkadresse haben.
* Jeder Hub des Netzes wird gehört, egal mit welcher Funkadresse: Die Karte **Mithörmodus** listet die Adressen (bis zu 8, die Klappe inbegriffen) mit ihrer Rolle, der Zahl der Pakete und dem Zeitpunkt des letzten. Die Liste **Log von** beschränkt das Log auf die Pakete eines Hubs und die an ihn gerichteten der Klappe. Erneutes Starten oder Beenden des Mithörens zeigt wieder alle.
* Das Log zeigt die Pakete beider so, als wären es die eigenen des ESP32: die der Klappe als empfangen (`beaconreq`, `assoc`, `start`, `online`, `data`, `ack`, `txcmd-ack`, `resync`), die des anderen Hubs als gesendet (`txbeacon`, `txassoc`, `txstart`, `txsleep`, `txwake`, `txack`, `txcmd`). `unknown` und `txunknown` sind Nachrichten, die die Firmware nicht benennen kann. Ein Paket, dessen Absender noch unklar ist, steht vollständig als `raw` im Log.
* Regelmässige Meldungen und die Antworten, die die Klappe wieder schlafen schicken, werden mit einem Zähler zusammengefasst; nur die jeweils letzte erscheint.
* Die Meldungen der Klappe werden wie üblich ausgewertet: [Durchgänge](#durchgaenge) erscheinen in der Liste, und Home Assistant folgt den Katzen weiter. Befehle an die Klappe werden abgelehnt.
* Der ESP32 hält nur die letzten 30 Zeilen. Die Statusseite offen lassen: Sie behält alle empfangenen, meldet verpasste (ein Browser kann verdeckte Tabs verlangsamen), und **Log speichern** lädt sie herunter. **Log leeren** leert das Log auf der Seite und auf dem ESP32. **Log speichern** kürzt verschlüsselte Pakete, denn aus ganzen lässt sich der Schlüssel der Klappe berechnen: Nur diese Datei weitergeben. **Mit ganzen Paketen speichern** ist für die eigene Fehlersuche. Ein vergebener Schlüssel steht nie im Log. Die **Rohdaten** eines anderen Hubs können den Schlüssel enthalten, also nicht veröffentlichen.
* Der Modus bleibt über Neustarts und Updates erhalten. Die LED ist blau.

Den ESP32 so aufstellen, dass er beide hört. Er teilt sein Funkteil mit dem WLAN, darum kann ein Paket verloren gehen: Was aufgezeichnet werden soll, wiederholen.

> [!IMPORTANT]
> Das Mithören **vor** dem Einstecken des anderen Hubs starten. Haben beide dieselbe Funkadresse, den anderen Hub ausstecken, bevor **Mithören beenden** gedrückt, die Einstellungen gelöscht oder eine ältere Firmware installiert wird, die diesen Modus nicht kennt.

<a id="command-key"></a>

#### Befehle für eine Klappe mit Records

Manche Klappen nehmen ihre Einstellungen als [Records](docs/PROTOCOL.md#records) entgegen, für die der aus ihren Meldungen gelernte Schlüsselstrom nicht reicht. Den Schlüssel dafür (Command Key) bekommt der Hub auf drei Wegen.

**Selbst vergeben.** Das macht der Hub von sich aus, sobald er an den Meldungen erkennt, dass die Klappe Records verwendet, und für ihre Sitzung noch keinen vollständigen Schlüssel hat. Bei einer neu gekoppelten Klappe braucht es dafür eine Statusmeldung und einen Durchgang: das Türchen einmal bewegen. Der Hub gibt der Klappe einen neuen Schlüssel vor und verwendet ihn, sobald eine Meldung damit lesbar ist. Bis dahin sendet er ihr keine Befehle. Das ist der schnellste Weg und der einzige, mit dem die [Ausgangssperre](#curfew) erscheint.

Nimmt die Klappe den Schlüssel nicht an, versucht es der Hub noch zweimal im Abstand von rund 10 Minuten, danach einmal am Tag. Von Hand geht es unter **Diagnose** mit **Schlüssel neu vergeben**. Im Mithörmodus vergibt der Hub keinen Schlüssel.

**Selbst ermitteln.** Gelingt die Vergabe nicht, ermittelt der Hub den Schlüssel selbst aus den Meldungen der Klappe. Den Fortschritt zeigen die Zeilen `KEYSEARCH …` im Log und **Schlüsselsuche** auf der Statusseite:

1. Er hört zu: Eine Statusmeldung und ein Durchgang (eine Katze, oder die Klappe öffnet sich ohne Chip) ergeben den grössten Teil des Schlüssels.
2. Dann fragt er bei jeder zweiten Anmeldung der Klappe ihren Speicher ab und probiert dabei die 256 möglichen Prüfsummen durch (höchstens rund 45 Minuten; geht eine Anfrage verloren, beginnt eine neue Runde).
3. Er liest den Speicher der Klappe, was die letzten Bytes ergibt. Im Log erscheint `Command key learnt for session …`.
4. Er stellt die Uhr der Klappe und prüft sie. Die Uhrzeit stimmt danach, das Datum in der Klappe eventuell nicht.

Die Abfragen ändern keine Einstellung der Klappe, nur ihre Uhr wird gestellt. Der Hub behält die Schlüssel der letzten 32 Sitzungen und verwendet sie wieder, wenn die Klappe zu einer davon zurückkehrt. In den [eigenen Tests](#stand-der-tests) war das nach jedem Batteriewechsel so, eine neue Suche war nicht nötig. Im Mithörmodus sendet diese Suche nichts.

**Von einem anderen Hub.** Der Hub lernt den Schlüssel auch aus Änderungen, die über einen anderen Hub gemacht werden:

1. **Mithören starten** drücken, dann den anderen Hub einstecken und warten, bis die Klappe mit ihm verbunden ist.
2. In dessen App den Verriegelungsmodus ein- oder zweimal ändern, zuletzt auf den gewünschten. Im Log erscheint `Command key learnt for session …`. Nach der **letzten** Änderung darauf warten, denn jederzeit kann eine neue Sitzung beginnen.
3. Den anderen Hub ausstecken, dann **Mithören beenden** drücken.

Auf der Statusseite steht unter **Hub** bei **Befehlsschlüssel** nun `bereit`. Statusseite und Home Assistant können dann:

* den Verriegelungsmodus **Unlocked**, **Keep In**, **Keep Out** und **Locked** setzen. Locked verhindert, dass Katzen von draussen hereinkommen; der Wert stammt von [PetHubLocal](https://github.com/plambrechtsen/pethublocal);
* die Rechte jeder Katze setzen: in Home Assistant **Unlocked**, **Indoor only**, **Keep Out** oder **Locked**, auf der Übersicht mit dem Schalter **Nur Wohnung** die ersten zwei. Schalter und Liste sind ausgegraut, bis die Klappe gemeldet hat, wo sie den Chip speichert. **Keep Out** lässt die Katze hinaus, aber nicht wieder herein; **Locked** sperrt beide Richtungen. Achte darauf, wo die Katze gerade ist, sonst wird sie womöglich ausgesperrt.

Mit demselben Schlüssel liest der Hub aus den Meldungen die Richtung der [Durchgänge](#durchgaenge) und die Batteriespannung. Letztere sendet die Klappe selten (beobachtet: einmal in einer Nacht). Bis dahin, und auch ohne Schlüssel, stammt der Wert aus den regelmässigen Anmeldungen der Klappe, die ihn unverschlüsselt enthalten. Dieser Rohwert ist nicht bei jeder Klappe richtig umgerechnet (beobachtet: 6,02 V statt 5,55 V). Sobald eine Meldung die Spannung genannt hat, zeigt er darum nur noch, wie sie sich seither verändert.

<a id="chips-der-klappe"></a>

**Chips der Klappe.** Kurz nachdem sich die Klappe verbunden hat, liest der Hub ihren Speicher von selbst: nach einem Neustart, nach dem Mithören oder wenn sie nach zwei Minuten Stille zurückkehrt. Ebenso, sobald sie meldet, dass über ihre Taste eine Katze hinzugefügt wurde. **Chips der Klappe lesen** unter **Katzen verwalten** liest ihn jederzeit neu.

**Aus der Klappe entfernen** (bei jeder Katze unter **Katzen verwalten**) löscht deren Chip aus dem Speicher der Klappe, wie es der offizielle Hub tut. Die Katze bleibt hier konfiguriert und wird über die Taste der Klappe wieder hinzugefügt. Der geschriebene Wert wurde aus Aufzeichnungen abgeleitet und an der Klappe bestätigt: Sie meldet das Entfernen, und die Katze wird wieder gelesen, wenn sie über ihre Taste neu hinzugefügt wird.

**Uhr der Klappe stellen** sendet den Befehl, den der offizielle Hub nach einer Änderung von Zeitzone oder Curfew sendet: UTC, ohne Zeitzone. Ein Feld **Versatz** daneben verschiebt die Zeit um so viele Minuten (um zu sehen, ob die Uhr der Klappe folgt; mit 0 wieder richtigstellen). Die Statusseite zeigt auch die Zeit, die die Klappe in ihre letzte Meldung schreibt (UTC, mit dem Command Key gelesen). Dass der Befehl die Uhr stellt, wurde vorwärts und rückwärts geprüft.

* Die Klappe sendet ihre Speicherplätze einzeln: Das Auslesen dauert einige Minuten. Ein Verriegelungs- oder Rechtebefehl hat Vorrang, danach beginnt das Auslesen von vorn.
* Die Katzen erhalten die Rechte, die in der Klappe gespeichert sind, und ihre Listen werden bedienbar.
* Ein Chip, der zu keiner konfigurierten Katze gehört, wird in einem freien Platz **als neue Katze angelegt** (`Pet 5`, …), samt Entitäten in Home Assistant. Benannt wird sie unter **Katzen verwalten**. **Katze löschen** löscht sie dort; ist ihr Chip noch in der Klappe, wird sie beim nächsten Auslesen wieder angelegt.
* Eine Katze, deren Chip nicht mehr in der Klappe ist, bleibt im Hub erhalten. Auf jeder Karte unter **Katzen verwalten** steht, ob die Katze **in der Klappe angelernt** ist. Bei **nicht angelernt** hat das letzte Auslesen ihren Chip nicht gefunden.

Zu beachten:

* Der Schlüssel gilt so lange wie die Sitzung der Klappe. Beginnt nach dem Entfernen der Batterien, einer neuen Kopplung oder an einem anderen Hub eine neue Sitzung, vergibt der Hub einen neuen. Kehrt die Klappe zu einer früheren Sitzung zurück, nimmt er den behaltenen.
* Das alles wurde an wenigen Klappen erarbeitet: Prüfe an der Klappe, ob ein Befehl das Erwartete bewirkt.

<a id="durchgaenge"></a>

#### Katzen bei einer Klappe mit langen Meldungen

Manche Klappen melden Durchgänge in [langen Meldungen](docs/PROTOCOL.md#long-reports). Der Abschnitt **Durchgänge** der Statusseite listet sie, neueste zuerst.

1. Die Katzen durch die Klappe gehen lassen. Der Hub findet heraus, wie ihre Chipnummern zu lesen sind, und bietet unter **Katzen verwalten** jeden unbekannten Chip mit seiner Nummer an: Namen eintippen und **Diese Katze hinzufügen** drücken. Mit dem [Command Key](#command-key) genügt dafür ein Record ohne Chip, wie er auf die meisten Durchgänge folgt. Ohne ihn wartet der Hub, um den richtigen Schlüssel zu erkennen, auf Durchgänge zweier Katzen, deren Chips mit dem Code des eigenen Landes (Ländercode des WLANs) oder eines Herstellers beginnen, oder auf mehrere Durchgänge einer Katze. Bei einer einzigen Katze genügt je ein Durchgang in jede Richtung: Den Record ohne Chip verraten dann seine Richtungsbytes, die immer gleich bleiben. Sie ergeben zugleich die Richtung aller Durchgänge. Records ohne Chip verschwinden aus der Liste, sobald sie erkannt sind.
2. Mit dem [Command Key](#command-key) der Sitzung, oder sobald der Record ohne Chip an seinen Richtungsbytes erkannt ist (Schritt 1), liest der Hub die Richtung selbst. Eine Katze, die nicht hindurchging, etwa weil sie nur schaute, bleibt, wo sie war. Als letztes Ereignis steht dann **ging nicht hinaus**, wenn die Klappe sie innen gelesen hat, und **kam nicht herein**, wenn aussen. Ohne den Schlüssel in einer Zeile, die zu einem beobachteten Durchgang gehört, wählen, was die Katze getan hat, und **Setzen** drücken: **Sie ging hinaus**, **Sie kam herein** oder, wenn sie nicht hindurchging, **Sie ging nicht hinaus** (innen gelesen) bzw. **Sie kam nicht herein** (aussen gelesen). Die übrigen Werte werden abgeleitet, und die Liste erscheint nicht mehr.
3. Die folgenden Durchgänge aktualisieren Aufenthaltsort und letztes Ereignis auf der Weboberfläche und in Home Assistant.

Eine Zeile mit **Record 2** (zweites Ereignis einer Meldung) war bisher immer ein Record ohne Chip. Mit dem Command Key blendet der Hub sie aus, sobald derselbe auf Durchgänge zweier verschiedener Katzen gefolgt ist; bis dahin steht dort **Zweites Ereignis, vermutlich ohne Chip**. Sollte einer doch eine Katze nennen, hat er eigene Richtungswerte, an die der Command Key nicht heranreicht: Auch dafür die Richtung einmal angeben. Nach einer neuen Kopplung werden die Katzen von selbst wiedererkannt; nur die Richtungen müssen erneut angegeben oder der Command Key neu aufgezeichnet werden.

* Jede Zeile der Liste wird auch [über MQTT veröffentlicht](MQTT_HOME_ASSISTANT.md#events-and-debug), ob ihr Chip nun zu einer Katze gehört oder nicht.
* Wurde die Richtung von Hand angegeben, kann eine Katze, die nur durch die Klappe schaut, als hinausgegangen gemeldet werden. [Den Aufenthaltsort setzen](MQTT_HOME_ASSISTANT.md#positions) korrigiert das.
* Als Zeit eines Durchgangs gilt der Empfang durch den Hub. Durchgänge, die die Klappe während eines Ausfalls des Hubs gespeichert hat, erhalten also die Zeit der Wiederverbindung.

## Home Assistant und MQTT

Ist MQTT konfiguriert, erscheint der Hub über MQTT Discovery in Home Assistant: als Gerät **SureFlap Katzenklappe** (Verriegelungsmodus, Batterie, Signalstärke der Klappe, WLAN-Signal des Hubs und letztes Ereignis) und mit einem Gerät pro Katze, das deren Namen trägt: Aufenthaltsort, Name, Einstellung des Aufenthaltsorts und bei einer [Klappe mit Records](#command-key) das Recht. Die Katzen sind von 1 bis 8 nummeriert (der Chipplatz einer registerbasierten Klappe). Beim Umbenennen bleiben Gerät, Entitäten und Verlauf darum erhalten.

Unter **Katzen verwalten** wird jede Katze benannt. **Katze löschen** löscht sie im Hub, samt Chip und Aufenthaltsort. Ist der Chip noch in der Klappe angelernt, zuerst **Aus der Klappe entfernen**, sonst kommt sie beim nächsten Lesen als neue Katze zurück. Hat eine Katze eine andere Tür benutzt, auf der Übersicht oder dort mit **Drinnen** / **Draussen** oder in Home Assistant den Aufenthaltsort setzen.

In den Einstellungen des Hubs lässt sich unter **Sprache in Home Assistant** zwischen Deutsch und Englisch wählen. Damit ändern sich die Namen der Entitäten und ihre Zustände («Draussen» wird zu «outside»), die Entity-IDs bleiben. Dashboards und Automationen, die Zustände vergleichen oder setzen, danach anpassen.

Topics, Nutzdaten, Entitäten und Befehle beschreibt [`MQTT_HOME_ASSISTANT.md`](MQTT_HOME_ASSISTANT.md) (englisch). Ein Beispiel für einen Dashboard-Abschnitt und optionale Automationen liegen in [`homeassistant/`](homeassistant/README.md).

<a id="ha-dashboard"></a>

### Dashboard für Home Assistant

<p align="center">
  <img src="docs/images/homeassistant.png" width="820" alt="Ansicht in Home Assistant: zwei Katzen mit Foto und Aufenthaltsort, Verriegelung mit vier Knöpfen, letztes Ereignis, Verbindung, Batterie und Signalstärken">
</p>

Den YAML-Code dieser Ansicht enthält [`homeassistant/dashboard-view.yaml`](homeassistant/dashboard-view.yaml), für Home Assistant auf Englisch [`dashboard-view.en.yaml`](homeassistant/dashboard-view.en.yaml). Die Ansicht zeigt, wer zu Hause ist, stellt Verriegelung und **Nur Wohnung** und korrigiert mit **Austragen** / **Eintragen** den Aufenthaltsort. Vor dem Sperren fragt sie nach. Beim beidseitigen Sperren und beim Aussperren warnt sie, wenn eine Katze draussen ist.

1. In HACS die Karte [button-card](https://github.com/custom-cards/button-card) installieren.
2. Die Fotos der Katzen in Home Assistant unter `config/www/images/` ablegen. Der Code erwartet `lilli.jpg` und `rocky.jpg`. Wurde der Ordner `www` dabei neu angelegt, Home Assistant neu starten.
3. Im Dashboard eine neue Ansicht anlegen, in ihren Einstellungen über das Menü mit den drei Punkten den YAML-Editor öffnen und den ganzen Inhalt der Datei einfügen.
4. Die Namen Lilli und Rocky und die Dateinamen der Fotos durch die eigenen ersetzen. Die Nummer in `catflap_pet_1` ist die Nummer der Katze im Hub.

Die Schalter **Nur Wohnung** gibt es nur bei einer [Klappe mit Records](#command-key). Bei anderen Klappen die beiden Karten mit `switch.catflap_pet_…_indoor` weglassen.

<a id="ha-pet-times"></a>

### Eigene Zeiten pro Katze

Die [Ausgangssperre](#curfew) gilt für alle Katzen. Soll jede Katze eigene Zeiten haben, schaltet Home Assistant ihren Schalter **Nur Wohnung** nach der Uhr. Dafür gibt es eine Vorlage (Blueprint): [`ausgang_pro_katze.yaml`](homeassistant/blueprints/automation/ausgang_pro_katze.yaml). Sie setzt ebenfalls eine [Klappe mit Records](#command-key) voraus.

1. In Home Assistant unter **Einstellungen → Automationen & Szenen → Blueprints** auf **Blueprint importieren** klicken und diese Adresse einfügen:

   ```text
   https://github.com/brunoz78/unsure-hub/blob/main/homeassistant/blueprints/automation/ausgang_pro_katze.yaml
   ```

2. Aus der Vorlage eine Automation erstellen, den Schalter **Nur Wohnung** der Katze wählen und die zwei Uhrzeiten setzen. Für jede weitere Katze eine eigene Automation erstellen.

Ausserhalb ihrer Zeit kommt die Katze noch herein, aber nicht mehr hinaus. Von Hand umschalten geht weiterhin und gilt bis zur nächsten Uhrzeit oder bis Hub oder Home Assistant neu starten.

Anders als die Ausgangssperre steht dieser Zeitplan nicht in der Klappe. Fällt Home Assistant oder der Hub aus, bleibt die letzte Einstellung bestehen, bis beide wieder laufen. Schlüpft eine Katze direkt hinter einer anderen durch, hält auch **Nur Wohnung** sie nicht auf.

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

Ohne PlatformIO geht es mit fertig gebauten Dateien (`sureflap_hub.bin` und `sureflap_hub_web.bin` in einem Ordner) und Python allein:

```powershell
python tools/wlan_update.py C:\Pfad\zum\Ordner --hub 192.168.1.42
```

Das Skript fragt das OTA-Passwort ab, überträgt Firmware und Webseiten und prüft danach, ob der Hub mit der neuen Version läuft.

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

## Ausgangssperre

> [!WARNING]
> Bei einer Klappe mit Records speichert die Klappe die Zeiten und bestätigt sie beim Rücklesen. Dass sie zur eingestellten Zeit auch sperrt, ist bisher nur mit einem kurzen Fenster an einer einzigen Klappe geprüft. Kontrolliere es an deiner Klappe, bevor du dich darauf verlässt, schon gar nicht während einer Abwesenheit.

Zwischen **Sperrzeit** und **Entsperrzeit** sollen die Katzen herein-, aber nicht hinauskommen. Bei einer Klappe mit Records:

* Die Zeiten stehen **in der Klappe**, nicht nur im Hub. Sie sollen darum auch bei einem Ausfall von Hub, Strom oder Funk gelten.
* Es gibt vier Fenster, jedes mit eigenem Schalter. Ein ausgeschaltetes Fenster behält seine Zeiten. Sind alle aus, gibt es keine Ausgangssperre.
* **Speichern** schreibt alle vier Fenster in die Klappe und liest sie zur Kontrolle zurück. Das dauert etwa eine halbe Minute, mit anderen Befehlen davor länger. Erst **im Speicher der Klappe bestätigt** heisst, dass sie angekommen sind.
* **Aus der Klappe lesen** holt den aktuellen Stand, auch Zeiten, die ein anderer Hub gesetzt hat.
* Nötig ist ein vom Hub [vergebener Schlüssel](#command-key). Der Hub vergibt ihn von sich aus; bis das geschehen ist, erscheint die Ausgangssperre nicht.

**Registerbasierte Klappen** speichern ihre Ausgangssperre ebenfalls selbst, mit einem einzigen Fenster. Sie erscheint, sobald der Hub die Klappe erkannt hat. Der Code dafür stammt aus den Ursprungsprojekten und wurde hier nicht getestet.

---

## Fehlersuche

Der Hub veröffentlicht die Meldungen seiner Protokollauswertung im MQTT-Topic `sureflap/debug` und gibt sie auf der seriellen USB-Konsole aus. Das **Log** (unter **Diagnose**) der Statusseite zeigt sie ebenfalls, zusammen mit den Funkpaketen.

* **WLAN-Passwort vertippt oder Hub nicht erreichbar:** Nach 3 Versuchen zu 90 Sekunden ohne WLAN (rund 5 Minuten) öffnet er den Zugangspunkt `SureFlap-hub` wieder für 5 Minuten, damit sich die Zugangsdaten am Handy korrigieren lassen. Ist ein OTA-Passwort gesetzt, fragt die Seite auch dort danach. Erscheint keine Seite, `http://192.168.4.1/` im normalen Browser öffnen.
* **Klappe verbindet sich nicht:** prüfen, ob der bisherige Hub ausgesteckt ist, dann das **Log** (unter **Diagnose**) der Statusseite lesen:
  * kein Paket empfangen: den ESP32 näher an die Klappe bringen und einmal ihre Einstelltaste drücken (das grüne Licht zeigt den Verbindungsmodus);
  * nur `beaconreq` oder wiederholtes `start`, während die misslungenen Sendungen zunehmen: Die Klappe hört die Antworten vermutlich nicht; den ESP32 näher heranbringen.
* **Klappe nimmt keine Befehle an** (orange statt grün): Die Klappe ist verbunden, hat aber den letzten Befehl nicht quittiert. Hilft weder ein Neustart des Hubs noch ein Batteriewechsel, unter **Diagnose** auf **Schlüssel neu suchen** drücken und das Türchen danach ein paarmal bewegen. Der Hub vergisst den Command Key und [vergibt einen neuen](#command-key). Gelingt das nicht, ermittelt er ihn; dann kann er bis zu 45 Minuten lang der Klappe nichts senden, sie behält so lange ihren Verriegelungsmodus. Die Katzen und Einstellungen bleiben erhalten.
* **OTA-Passwort vergessen:** `sureflap_hub_merged.bin` [über USB](#installation) nochmals aufspielen und den Hub neu konfigurieren. Alle Einstellungen und der Zustand der Klappe gehen verloren.
* **Auf Werkseinstellungen zurücksetzen über WLAN:** `factory reset` in eine Textdatei schreiben und sie als Dateisystem-Image mit dem OTA-Passwort senden: `python espota.py -i <Adresse des Hubs> -a <OTA-Passwort> -s -f reset.txt` (`espota.py` liegt in `.pio/packages/framework-arduinoespressif32/tools`). Der Hub löscht alle Einstellungen und den Zustand der Klappe samt Command Key und startet wie beim ersten Mal mit dem Zugangspunkt `SureFlap-hub`.
* **Befehle scheitern mit der Aufforderung, den Schlüssel im Mithörmodus aufzuzeichnen:** Eine Klappe mit Records hat noch keinen Command Key oder eine neue Sitzung begonnen (Kopplung, anderer Hub). **Schlüsselsuche** auf der Statusseite zeigt, wie weit der Hub mit dem [Ermitteln](#command-key) ist, die Zeile bei **Schlüssel neu vergeben** den Stand der Vergabe; im Mithörmodus lässt er sich auch aufzeichnen.
* **Verriegelungsbefehle scheitern mit `waiting for key verification`, oder im Log steht `Holding key`:** Das ist Absicht. Der Hub bestätigt erst die Uhr der Klappe über eine gerade und eine ungerade Stunde, bevor er schreibt, damit eine falsche Zeitzone oder abweichende Uhr nie die Verriegelung umstellt. Zeitzone und Uhrzeit des Hubs prüfen und ob die Uhr der Klappe beim Koppeln damit übereinstimmte.
* **HA bestätigt die Verriegelung, aber die Stifte bewegen sich nicht:** Das Drehrad der Klappe muss auf **Position 1 (Unlocked)** stehen; andere Stellungen haben Vorrang vor Funkbefehlen. Auch die Batteriespannung prüfen (unter `4.9 V` kann der Motor stehen bleiben).
* **Eintritte werden erkannt, Austritte nie:** Manche Connect-Geräte senden `0x61` für Eintritte und für Austritte in normalem Tempo (`0x40` für Hineinschauen, `reg 621` nur für schnelle Austritte ohne Chip). Auf der Konfigurationsseite **Bei jeder Eintrittsmeldung zwischen drinnen und draussen wechseln** ankreuzen: `0x61` wechselt dann im entriegelten Zustand zwischen drinnen und draussen und gilt bei Curfew / Keep In / Locked immer als drinnen. Von Hand korrigieren mit `select.catflap_pet_<slot>_location`.
* **Schwaches Signal oder Aussetzer:** Den Hub näher zur Klappe stellen, er braucht nur Strom und WLAN. Als Richtwert gelten höchstens 10 Meter, dicke Wände und Metall verkürzen das. Die Klappe funkt fest auf Kanal 15 (2425 MHz): WLAN mit 2,4 GHz in der Nähe möglichst auf Kanal 1 oder 11 stellen. Das 5-GHz-WLAN des Hubs stört nicht.
* **Doppelte Sensoren mit `_2` in Home Assistant:** prüfen, dass keine andere Bridge auf demselben Broker veröffentlicht, die veralteten Entitäten entfernen (**Einstellungen → Geräte & Dienste → Entitäten**) und den Hub neu starten.
* **Die Uhr der Klappe stimmt nach einem Batteriewechsel nicht mehr:** Das Entfernen der Batterien setzt sie zurück, siehe den Hinweis unter [Uhr der Klappe](#uhr-der-klappe). Bei einer Klappe mit Records stellt der Hub die Uhr selbst, sobald er den [Command Key](#command-key) der Sitzung hat.

---

<a id="zurueck-zum-offiziellen-hub"></a>

## Zurück zum offiziellen SureFlap-Hub

Die gelernten Mikrochips der Katzen sind in der Klappe selbst gespeichert, der Wechsel zurück dauert darum weniger als eine Minute:

1. Den ESP32-C5 ausstecken oder ausschalten (zwingend, wenn er die Adresse des offiziellen Hubs benutzt).
2. Den offiziellen SureFlap-Hub einstecken und warten, bis seine Ohren dauerhaft grün leuchten.
3. Die Kopplungstaste (Zahnrad) der Klappe drücken oder die Batterien kurz entfernen, damit sie sich wieder am offiziellen Hub anmeldet.

---

## Protokoll

[`docs/PROTOCOL.md`](docs/PROTOCOL.md) (englisch) beschreibt den Verbindungsaufbau über IEEE 802.15.4 / MiWi, das Lernen des XOR-Schlüsselstroms, die allgemeine Prüfsummenregel (`XOR(plain[4..L-1]) == 0x2C`) und die Register.

## Entwicklung

<a id="selbst-bauen"></a>

### Selbst bauen und flashen

Mit [PlatformIO](https://platformio.org/) im Projektordner (unter Windows PowerShell oder CMD verwenden, nicht Git Bash):

```bash
pio run -t upload                # Firmware
pio run -t uploadfs -t monitor   # Webseiten (data/), danach das serielle Log
```

Es braucht beides: Ohne die Webseiten antwortet der Hub mit `Asset missing` und lässt sich nicht konfigurieren.

Oder mit ESP-IDF 5.5, wo die Webseiten ebenfalls separat geschrieben werden:

```bash
idf.py set-target esp32c5 && idf.py build flash
python tools/pack_web.py data build/web
python $IDF_PATH/components/spiffs/spiffsgen.py 0x20000 build/web build/storage.bin
esptool.py --chip esp32c5 write_flash 0x3A0000 build/storage.bin
```

### Webseiten und Tests

Die Webseiten liegen in `data/` (HTML, CSS und JavaScript). Sie sind nicht Teil der Firmware, sondern liegen auf einer eigenen SPIFFS-Partition (`storage` in `partitions.csv`) und werden mit `pio run -t uploadfs` geschrieben. Eine Änderung daran braucht darum keine neue Firmware. Platzhalter der Form `{{NAME}}` ersetzt `src/web_ui.c`; die Statusseite liest `/api/status` und, solange ihr Log unter **Diagnose** offen ist, `/api/log`. Dieses Log hält die letzten Zeilen im Speicher (`src/debug_log.c`). Es ist ohne Passwort lesbar, darum darf keine Zeile einen Schlüssel enthalten. Menü, Darstellung und Symbole stehen in `data/menu.js`. Die englischen Texte zu den deutschen Seiten und Meldungen stehen in `data/lang.js`, die der Statusseite nebeneinander in `data/app.js`. Eine neue Webdatei braucht eine Route in `src/web_ui.c`. `tools/pack_web.py` komprimiert die Dateien ohne Platzhalter; der Hub liefert sie auch unkomprimiert aus, wie PlatformIO sie schreibt.

Die Protokolllogik (`src/flap.c`), die Records (`src/record.c`), der Schlüssel, den der Hub der Klappe vergibt (`src/surenet_key.c`), das Lesen der Pakete im Mithörmodus (`src/listen.c`), das Aufzeichnen eines Befehls (`src/capture.c`), der Rohmitschnitt (`src/rawdump.c`), die Signalstärke (`src/rssi.c`), die Schlüsselsuche und ‑vergabe (in `src/flap.c`) und die deutschen Texte für Home Assistant (`src/ha_text.c`) werden auf dem Computer getestet:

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
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/flap.c src/record.c src/surenet_key.c test/test_keysearch.c -lm -o test_keysearch && ./test_keysearch
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/flap.c src/record.c src/surenet_key.c test/test_assign.c -lm -o test_assign && ./test_assign
gcc -std=gnu11 -Wall -Wextra -Werror -I src src/ha_text.c src/flap.c src/record.c src/surenet_key.c test/test_ha_text.c -lm -o test_ha_text && ./test_ha_text
```

## Projektaufbau

| Pfad | Inhalt |
| --- | --- |
| `src/main.c` | Einstiegspunkt: Funk 802.15.4 und WLAN |
| `src/flap.c`, `src/flap.h` | Protokollauswertung und Zustand der Katzen, in reinem C |
| `src/listen.c`, `src/listen.h` | Mithörmodus: Pakete der Klappe und eines anderen Hubs unterscheiden, in reinem C |
| `src/record.c`, `src/record.h` | Records mancher Klappen: Einstellbefehle und der Schlüssel dafür, in reinem C |
| `src/capture.c`, `src/capture.h` | Aufzeichnung eines vollständigen Befehls eines anderen Hubs, in reinem C |
| `src/session.c`, `src/session.h` | Anmeldung im Browser: Form und Dauer des Cookies, in reinem C |
| `src/redact.c`, `src/redact.h` | hält den Schlüssel der Klappe aus dem Log heraus, in reinem C |
| `src/rawdump.c`, `src/rawdump.h` | Rohmitschnitt der letzten Pakete eines anderen Hubs, in reinem C |
| `src/rssi.c`, `src/rssi.h` | Mittelwert der Signalstärken (Klappe, WLAN), in reinem C |
| `src/ha_text.c`, `src/ha_text.h` | deutsche und englische Texte für Home Assistant |
| `src/bridge.c` | MQTT, Discovery für Home Assistant, Zeit und gespeicherter Zustand der Klappe |
| `src/web_ui.c`, `src/captive_dns.c` | Weboberfläche, Anmeldeseite des Einrichtungs-WLANs |
| `src/hub_config.c` | im Flash gespeicherte Konfiguration |
| `src/ota.c` | Updates nach dem ArduinoOTA-Protokoll |
| `src/debug_log.c`, `src/status_led.c` | Log der Statusseite, Status-LED |
| `data/` | Weboberfläche, auf eigener SPIFFS-Partition |
| `test/` | Tests der reinen C-Module, laufen auf dem Computer |
| `homeassistant/` | Dashboard-Ansicht, Dashboard-Abschnitt, Automationen und Blueprint mit Installationshinweisen |
| `MQTT_HOME_ASSISTANT.md` | MQTT-Topics, Entitäten und Befehle für Home Assistant |
| `docs/PROTOCOL.md` | Protokollreferenz |
| `tools/wlan_update.py` | Firmware und Webseiten über WLAN übertragen, ohne PlatformIO |
| `docs/images/` | Bilder der Weboberfläche, mit erfundenen Angaben |
| `platformio.ini`, `CMakeLists.txt`, `sdkconfig.defaults`, `partitions.csv` | Build und Flash-Aufteilung, für PlatformIO und ESP-IDF |

## Dank und Lizenz

Die Registerdefinitionen bauen auf dem Reverse Engineering der [PetHubLocal](https://github.com/plambrechtsen/pethublocal)-Community auf. Veröffentlicht unter der [MIT-Lizenz](LICENSE).
