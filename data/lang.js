// The language of the web interface: German or English, chosen on the page and kept by the browser.
// The pages and the messages of the hub (src/web_ui.c) are written in German: tr() gives their
// English. app.js has both texts side by side, in L().
var LANG = (() => {
    let kept = null;
    try { kept = localStorage.getItem('lang'); } catch { /* no storage: the language of the browser */ }
    return kept === 'de' || kept === 'en' ? kept : /^de\b/i.test(navigator.language) ? 'de' : 'en';
})();

function L(german, english) {
    return LANG === 'en' ? english : german;
}

const ENGLISH = {
    // the status page
    'Status der Katzenklappe': 'Cat flap status',
    'Lädt…': 'Loading…',
    'Verriegelung': 'Lock',
    'Entriegelt': 'Unlocked', 'Nur hinein': 'Keep In', 'Nur hinaus': 'Keep Out', 'Verriegelt': 'Locked',
    'Letzter Befehl:': 'Last command:',
    'Batterie': 'Battery',
    'Signal der Klappe': 'Signal of the flap',
    'WLAN des Hubs': 'Wi-Fi of the hub',
    'Letztes Ereignis': 'Last event',
    'Tiere': 'Pets',
    'Chips der Klappe lesen': 'Read the chips of the flap',
    'Durchgänge': 'Passages',
    'Nichts seit dem Start des Hubs': 'Nothing since the hub started',
    'Ausgangssperre': 'Curfew',
    'Ausgangssperre:': 'Curfew:',
    'Nur im Hub, nicht in der Klappe gespeichert': 'In the hub only, not stored in the flap',
    'Der Hub stellt die Klappe in diesen Zeiten auf «Nur hinein» und danach wieder auf «Entriegelt». Fallen der Hub, sein Strom oder die Funkverbindung aus, bleibt die Klappe im letzten Modus: Ein Tier kommt dann vielleicht nicht mehr hinaus oder kann nachts hinaus. Verlass dich nicht darauf, wenn du weg bist.':
        'During these times the hub sets the flap to “Keep In”, and afterwards back to “Unlocked”. If the hub, its power or the radio link fails, the flap stays in its last mode: a pet may then be unable to go out, or go out at night. Do not rely on it while you are away.',
    'Fenster': 'Window', 'Von': 'From', 'Bis': 'To',
    'Ausgangssperre einschalten': 'Enable curfew',
    'Dieses Fenster leeren': 'Empty this window',
    'Zeiten speichern': 'Save times',
    'Datum und Zeit': 'Date and time',
    'Befehlsschlüssel': 'Command key',
    'Schlüsselsuche': 'Key search',
    'Sitzung der Klappe': 'Flap session',
    'Uhr der Klappe': 'Clock of the flap',
    'Diagnose': 'Diagnostics',
    'Mithörmodus': 'Listening mode',
    'Zustand:': 'State:',
    'Mithören starten': 'Start listening',
    'Funkadresse dieses Hubs:': 'Radio address of this hub:',
    'Log von': 'Log of',
    'Anzeigen': 'Show',
    'Schlüssel neu suchen': 'Search the key again',
    'Nur wenn die Klappe verbunden ist, aber keine Befehle annimmt': 'Only if the flap is connected but takes no commands',
    'Uhr der Klappe stellen': 'Set the clock of the flap',
    'Sendet die Zeit um so viele Minuten verschoben, um die Klappe zu testen: 0 sendet die richtige Zeit':
        'Sends the time shifted by this many minutes, to test the flap: 0 sends the right time',
    'Versatz': 'Offset', 'Min.': 'min',
    'Die Tags im Feld kommen nie in dieses Log, die serielle Konsole erhält weiterhin jede Zeile. Ein leeres Feld stellt die Standardliste wieder her.':
        'The tags in the field never reach this log; the serial console still gets every line. An empty field puts the default list back.',
    'Log speichern': 'Save the log',
    'Log leeren': 'Clear the log',
    'Tags, die nie behalten werden, mit Komma getrennt': 'Tags never kept, comma-separated',
    'Tags, die das Log nie behält, mit Komma getrennt': 'Tags the log never keeps, comma-separated',
    'Der übliche Ablauf: online, checkin, mac-ack, txsleep. Pakete: data, txcmd, txcmd-ack, txkey, resync, txack, txwake, beaconreq, flapack, raw, unknown. Der Hub selbst: bridge, stacks, ver, keys, key-learned, key-recovered, listen, listen-hub, wire, report, chip, started.':
        'The routine cycle: online, checkin, mac-ack, txsleep.\nFrames: data, txcmd, txcmd-ack, txkey, resync, txack, txwake, beaconreq, flapack, raw, unknown.\nThe hub itself: bridge, stacks, ver, keys, key-learned, key-recovered, listen, listen-hub, wire, report, chip, started.',
    'Filtern': 'Filter',
    'Rohdaten (anderer Hub)': 'Raw data (other hub)',
    'Jedes gehörte Paket an den oder vom anderen Hub, die letzten 100 bleiben. Pakete mit den Tags im Feld werden gleich verworfen und belegen keinen Platz. Ein leeres Feld stellt die Standardliste wieder her.':
        'Every frame heard to or from the other hub, the last 100 are kept. Frames with the tags in the field are dropped as they arrive and take no place. An empty field puts the default list back.',
    'Rohdaten speichern': 'Save the raw data',
    'Rohdaten leeren': 'Clear the raw data',
    'Tags, die die Rohdaten nie behalten, mit Komma getrennt': 'Tags the raw data never keep, comma-separated',
    'Von der Klappe gehört: online, beaconreq, ack, txcmd-ack, flapack, resync, data, start, assoc. Von einem Hub gehört: txsleep, txack, txwake, txbeacon, txcmd, txkey, txstart, txassoc. Nicht entschlüsselt: mac-ack, raw, unknown.':
        'Heard from the flap: online, beaconreq, ack, txcmd-ack, flapack, resync, data, start, assoc.\nHeard from a hub: txsleep, txack, txwake, txbeacon, txcmd, txkey, txstart, txassoc.\nUndecoded: mac-ack, raw, unknown.',
    'Einstellungen': 'Settings',
    'Hub neu starten': 'Restart the hub',

    // the settings
    'Unsure Hub einrichten': 'Unsure Hub setup',
    'WLAN, MQTT und Katzenklappe einrichten. Ein leeres Passwortfeld behält das bisherige Passwort. Das WLAN-Passwort wird aber gelöscht, wenn sich die SSID ändert, und das MQTT-Passwort, wenn kein Benutzer angegeben ist.':
        'Set up Wi-Fi, MQTT and the cat flap. A password left blank keeps its current value, but the Wi-Fi one is dropped when the SSID changes, and the MQTT one without a user.',
    'WLAN': 'Wi-Fi',
    'SSID (5-GHz-Netz)': 'SSID (5 GHz network)',
    'Passwort': 'Password',
    'Ländercode (2 Buchstaben nach ISO, z. B. CH, DE, AT)': 'Country code (2-letter ISO, e.g. CH, GB, US)',
    'MQTT-Server (IP oder Hostname)': 'MQTT server (IP or host name)',
    'MQTT-Port': 'MQTT port', 'MQTT-Benutzer': 'MQTT user', 'MQTT-Passwort': 'MQTT password',
    'Topic-Präfix': 'Topic prefix', 'Discovery-Präfix': 'Discovery prefix',
    'Katzenklappe': 'Cat flap',
    'Bei jeder Eintrittsmeldung zwischen drinnen und draussen wechseln (für Klappen, die Austritte als Eintritte melden)':
        'Toggle inside / outside on every entry report (for flaps that report exits as entries)',
    'Batterien (für die Anzeige in Prozent)': 'Batteries (for the battery percentage)',
    'Alkaline, 4 Zellen (4,4 V leer, 6,0 V voll)': 'Alkaline, 4 cells (4.4 V empty, 6.0 V full)',
    'NiMH-Akkus, 4 Zellen': 'NiMH rechargeable, 4 cells',
    'NiMH-Akkus, 5 Zellen': 'NiMH rechargeable, 5 cells',
    'Uhr': 'Clock',
    'Zeitzone (POSIX-TZ-Angabe, muss zur Uhr der Klappe passen)': 'Time zone (POSIX TZ string, must match the clock of the flap)',
    'NTP-Server': 'NTP server',
    'Sicherheit': 'Security',
    'OTA-Passwort, mindestens 8 Zeichen (gilt auch für diese Weboberfläche, Benutzer: admin)':
        'OTA password, at least 8 characters (also for this web interface, user: admin)',
    'unverändert, wenn leer': 'unchanged if blank',
    'Einstellungen speichern': 'Save settings',
    'Firmware aktualisieren': 'Firmware update',
    'Ausgangssperre des Hubs anzeigen': 'Show the curfew of the hub',
    'Achtung: Diese Ausgangssperre gibt es nur im Hub. Sie wird nicht in der Klappe gespeichert.':
        'Mind: this curfew only exists in the hub. It is not stored in the flap.',
    'Fallen der Hub, sein Strom oder die Funkverbindung aus, bleibt die Klappe im letzten Modus: Ein Tier kommt dann vielleicht nicht mehr hinaus oder kann nachts hinaus. Verlass dich nicht darauf, wenn du weg bist.':
        'If the hub, its power or the radio link fails, the flap stays in its last mode: a pet may then be unable to go out, or go out at night. Do not rely on it while you are away.',
    'Das Häkchen blendet die Ausgangssperre auf der Statusseite und in Home Assistant ein. Solange sie eingeschaltet ist, bleibt sie immer sichtbar. Klappen, die ihre Zeiten selbst speichern, zeigen sie auch ohne Häkchen.':
        'The box shows the curfew on the status page and in Home Assistant. While it is on, it always stays visible. Flaps storing the times themselves show it without the box too.',
    'Image der Anwendung (.bin, wie an 0x20000 geflasht). Einstellungen und Tiere bleiben erhalten.':
        'Application image (.bin, as flashed at 0x20000). Settings and pets are kept.',
    'Hochladen und neu starten': 'Upload and restart',
    'Zuerst die .bin-Datei auswählen.': 'Choose the .bin file first.',
    'Zurück zur Statusseite': 'Back to the status page',

    // the messages of the hub
    'Bitte warten…': 'Please wait…',
    'Zurück': 'Back',
    'Gespeichert': 'Saved',
    'Der Hub startet mit den neuen Einstellungen.': 'The hub restarts with the new settings.',
    'Neustart': 'Restart',
    'Der Hub startet neu.': 'The hub is restarting.',
    'Ungültige Einstellungen': 'Invalid settings',
    'Unerwartete Grösse des Formulars.': 'Unexpected size of the form.',
    'Ein Wert ist zu lang.': 'A value is too long.',
    'Der MQTT-Port muss zwischen 1 und 65535 liegen.': 'The MQTT port must be between 1 and 65535.',
    'Die SSID des WLANs fehlt.': 'The SSID of the Wi-Fi is missing.',
    'Der MQTT-Server fehlt.': 'The MQTT server is missing.',
    'Für den neuen MQTT-Server das MQTT-Passwort neu eingeben.': 'Enter the MQTT password again for the new MQTT server.',
    'Ein Topic-Präfix darf weder + noch # enthalten und nicht mit / beginnen oder enden.':
        'A topic prefix must not contain + or #, nor start or end with /.',
    'Das OTA-Passwort braucht mindestens 8 Zeichen.': 'The OTA password needs at least 8 characters.',
    'Ungültige Anfrage': 'Invalid request',
    'Unerwartetes Formular.': 'Unexpected form.',
    'Ungültiges Tier': 'Invalid pet',
    'Nötig ist ein Name ohne Komma mit höchstens 31 Bytes.': 'A name without a comma is needed, 31 bytes at most.',
    'Eine Richtung wählen.': 'Choose a direction.',
    'Ein Tier und einen Aufenthaltsort wählen.': 'Choose a pet and a position.',
    'Die Zeiten der Ausgangssperre müssen die Form HH:MM haben.': 'The curfew times must be of the form HH:MM.',
    'Die Fenster der Ausgangssperre müssen die Form HH:MM bis HH:MM haben.': 'The curfew windows must be of the form HH:MM to HH:MM.',
    'Unbekannter Befehl.': 'Unknown command.',
    'Die Liste der Tags ist zu lang.': 'The list of tags is too long.',
    'Einen Hub der Liste wählen.': 'Choose a hub of the list.',
    'Die Adresse muss aus 16 Hexziffern bestehen.': 'The address must be 16 hex digits.',
    'Ein oder aus wählen.': 'Choose on or off.',
    'Zuerst ein OTA-Passwort setzen': 'Set an OTA password first',
    'Kein Firmware-Image in passender Grösse': 'Not a firmware image of a suitable size',
    'Das Update lässt sich nicht starten': 'The update cannot be started',
    'Übertragung unterbrochen': 'Transfer interrupted',
    'Kein Firmware-Image': 'Not a firmware image',
    'Ungültiges Firmware-Image': 'Invalid firmware image',
    'Firmware eines anderen Projekts': 'Firmware of another project',
    'Die neue Firmware lässt sich nicht aktivieren': 'The new firmware cannot be activated',
    'Aktualisiert: Der Hub startet mit der neuen Firmware': 'Updated: the hub restarts with the new firmware'
};

// The English of a German text of the pages; a text without one is shown as it is.
function tr(text) {
    if (LANG !== 'en') return text;
    const key = text.trim().replace(/\s+/g, ' ');
    const english = Object.hasOwn(ENGLISH, key) ? ENGLISH[key]
        : key.replace(/^Beginn von Fenster (\d)$/, 'Start of window $1').replace(/^Ende von Fenster (\d)$/, 'End of window $1')
            .replace(/^Fenster (\d) aktiv$/, 'Window $1 on');
    return english === key ? text : text.replace(/^(\s*)[^]*?(\s*)$/, (m, before, after) => before + english + after);
}

// The page itself, and the buttons changing its language: runs once the page is there.
(() => {
    document.documentElement.lang = LANG;
    if (LANG === 'en') {
        const texts = document.createTreeWalker(document.documentElement, NodeFilter.SHOW_TEXT);
        while (texts.nextNode()) {
            const node = texts.currentNode;
            if (node.data.trim() && !/^(SCRIPT|STYLE)$/.test(node.parentNode.nodeName)) node.data = tr(node.data);
        }
        for (const name of ['title', 'placeholder', 'aria-label']) {
            document.querySelectorAll(`[${name}]`).forEach(node => node.setAttribute(name, tr(node.getAttribute(name))));
        }
    }
    const buttons = document.getElementById('lang');
    if (!buttons) return;
    for (const [lang, name] of [['de', 'Deutsch'], ['en', 'English']]) {
        const button = document.createElement('button');
        button.type = 'button';
        button.lang = lang;
        button.textContent = lang.toUpperCase();
        button.title = name;
        button.setAttribute('aria-label', name);
        button.setAttribute('aria-pressed', lang === LANG);
        button.addEventListener('click', () => {
            if (lang === LANG) return;
            try { localStorage.setItem('lang', lang); } catch { return; }
            if (window.saveViewState) saveViewState();
            location.reload();
        });
        buttons.append(button);
    }
})();
