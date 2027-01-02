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
    'Übersicht': 'Overview',
    'Mithörmodus: Der Klappe wird nichts gesendet. Zur Diagnose': 'Listening mode: nothing is sent to the flap. To the diagnostics',
    'Neuer Chip gelesen: Katze benennen': 'New chip read: name the pet',
    'Lädt…': 'Loading…',
    'Verriegelung': 'Lock',
    'Entsperren': 'Unlock', 'Katzen einsperren': 'Keep pets in', 'Katzen aussperren': 'Keep pets out', 'Beidseitig sperren': 'Lock both ways',
    'Letzter Befehl:': 'Last command:',
    'Batterie': 'Battery',
    'Signal der Klappe': 'Signal of the flap',
    'WLAN des Hubs': 'Wi-Fi of the hub',
    'Letztes Ereignis': 'Last event',
    'Katzen': 'Pets',
    'Weitere Katze': 'Another pet',
    'Die Katze an der Klappe selbst anlernen: deren Taste «Haustier hinzufügen» einmal kurz drücken.': 'Teach the flap the pet: press its «add pet» button once, briefly.',
    'Die Katze durch die Klappe gehen lassen oder die Chips der Klappe lesen.': 'Let the pet go through the flap, or read the chips of the flap.',
    'Dem neuen Chip hier einen Namen geben.': 'Give the new chip a name here.',
    'Chips der Klappe lesen': 'Read the chips of the flap',
    'Durchgänge': 'Passages',
    'Nichts seit dem Start des Hubs': 'Nothing since the hub started',
    'Ausgangssperre': 'Curfew',
    'Ausgangssperre:': 'Curfew:',
    'Fenster': 'Window', 'Sperrzeit': 'Lock at', 'Entsperrzeit': 'Unlock at', 'Ein': 'On', 'Fenster ein': 'Window on',
    'Ausgangssperre einschalten': 'Enable curfew',
    'Noch nicht gespeichert': 'Not saved yet',
    'Zeiten speichern': 'Save times',
    'Datum und Zeit': 'Date and time',
    'Befehlsschlüssel': 'Command key',
    'Schlüsselsuche': 'Key search',
    'Sitzung der Klappe': 'Flap session',
    'Uhr der Klappe': 'Clock of the flap',
    'Mithörmodus': 'Listening mode',
    'Zustand': 'State',
    'Mithören starten': 'Start listening',
    'Funkadresse': 'Radio address',
    'Log von': 'Log of',
    'Anzeigen': 'Show',
    'Schlüssel neu suchen': 'Search the key again',
    'Nur wenn die Klappe verbunden ist, aber keine Befehle annimmt': 'Only if the flap is connected but takes no commands',
    'Schlüssel neu vergeben': 'Assign a new key',
    'Macht der Hub sonst von selbst. Nur nötig, wenn die Ausgangssperre fehlt oder Befehle nicht ankommen.': 'The hub normally does this by itself. Only needed if the curfew is missing or commands do not arrive.',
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
    'Mit ganzen Paketen speichern': 'Save with whole frames',
    'Zum Weitergeben nur «Log speichern» verwenden: Es kürzt verschlüsselte Pakete, denn aus ganzen lässt sich der Schlüssel der Klappe berechnen.':
        'To share a log, only use «Save the log»: it cuts enciphered frames short, as the key of the flap can be worked out from whole ones.',
    'Die Rohdaten können den Schlüssel der Klappe enthalten: nicht veröffentlichen.': 'The raw data may contain the key of the flap: do not publish them.',
    'Jedes gehörte Paket an den oder vom anderen Hub, die letzten 100 bleiben. Pakete mit den Tags im Feld werden gleich verworfen und belegen keinen Platz. Ein leeres Feld stellt die Standardliste wieder her.':
        'Every frame heard to or from the other hub, the last 100 are kept. Frames with the tags in the field are dropped as they arrive and take no place. An empty field puts the default list back.',
    'Rohdaten speichern': 'Save the raw data',
    'Rohdaten leeren': 'Clear the raw data',
    'Tags, die die Rohdaten nie behalten, mit Komma getrennt': 'Tags the raw data never keep, comma-separated',
    'Von der Klappe gehört: online, beaconreq, ack, txcmd-ack, flapack, resync, data, start, assoc. Von einem Hub gehört: txsleep, txack, txwake, txbeacon, txcmd, txkey, txstart, txassoc. Nicht entschlüsselt: mac-ack, raw, unknown.':
        'Heard from the flap: online, beaconreq, ack, txcmd-ack, flapack, resync, data, start, assoc.\nHeard from a hub: txsleep, txack, txwake, txbeacon, txcmd, txkey, txstart, txassoc.\nUndecoded: mac-ack, raw, unknown.',
    'Einstellungen': 'Settings',

    // the settings
    'Unsure Hub einrichten': 'Unsure Hub setup',
    'WLAN': 'Wi-Fi',
    'Name des 5-GHz-Netzes': 'Name of the 5 GHz network',
    'Land': 'Country', 'Zwei Buchstaben nach ISO, z. B. CH, DE, AT': 'Two letters, ISO, e.g. CH, GB, US',
    'Passwort': 'Password', 'Benutzer': 'User',
    'Bei einem anderen Netz neu eingeben': 'Enter it again for another network',
    'Erweitert: Präfixe': 'Advanced: prefixes',
    'Topic-Präfix': 'Topic prefix', 'Discovery-Präfix': 'Discovery prefix',
    'Katzenklappe': 'Cat flap',
    'Sprache in Home Assistant': 'Language in Home Assistant',
    'Namen und Zustände der Entitäten. Nach einem Wechsel Dashboards und Automationen anpassen.': 'Names and states of the entities. After a change, adapt dashboards and automations.',
    'Batterien': 'Batteries',
    'Alkaline, 4 Zellen': 'Alkaline, 4 cells',
    'NiMH-Akkus, 4 Zellen': 'NiMH rechargeable, 4 cells',
    'NiMH-Akkus, 5 Zellen': 'NiMH rechargeable, 5 cells',
    'Klappe meldet Austritte als Eintritte': 'The flap reports exits as entries',
    'Bei jeder Eintrittsmeldung zwischen drinnen und draussen wechseln (für Klappen, die Austritte als Eintritte melden)':
        'Toggle inside / outside on every entry report (for flaps that report exits as entries)',
    'Ausgangssperre anzeigen': 'Show the curfew',
    'Uhr': 'Clock',
    'Zeitzone (POSIX)': 'Time zone (POSIX)', 'Muss zur Uhr der Klappe passen': 'Must match the clock of the flap',
    'Zeitserver': 'Time server',
    'Unsure Hub: Anmelden': 'Unsure Hub: Sign in', 'Anmelden': 'Sign in', 'Angemeldet bleiben': 'Stay signed in',
    'Bei der Einrichtung des Hubs festgelegt': 'Chosen when the hub was set up', 'Das Passwort stimmt nicht.': 'The password is wrong.',
    'Nicht angemeldet': 'Not signed in',
    'Passwort des Hubs': 'Password of the hub', 'Hub-Passwort': 'Hub password',
    'Mindestens 8 Zeichen. Gilt für die Anmeldung und für Updates. Ein neues meldet alle Geräte ab.':
        'At least 8 characters. For the sign-in and for updates. A new one signs all devices out.',
    'unverändert': 'unchanged',
    'Installiert:': 'Installed:',
    'Datei sureflap_hub.bin': 'File sureflap_hub.bin',
    'Einstellungen und Katzen bleiben erhalten.': 'Settings and pets are kept.',
    'Hochladen und neu starten': 'Upload and restart',
    'Zuerst die .bin-Datei auswählen.': 'Choose the .bin file first.',
    'Nach dem Speichern startet der Hub neu.': 'The hub restarts after saving.',
    'Speichern': 'Save',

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
    'Das Hub-Passwort braucht mindestens 8 Zeichen.': 'The hub password needs at least 8 characters.',
    'Ungültige Anfrage': 'Invalid request',
    'Unerwartetes Formular.': 'Unexpected form.',
    'Ungültige Katze': 'Invalid pet',
    'Nötig ist ein Name ohne Komma mit höchstens 31 Bytes.': 'A name without a comma is needed, 31 bytes at most.',
    'Eine Richtung wählen.': 'Choose a direction.',
    'Eine Katze und einen Aufenthaltsort wählen.': 'Choose a pet and a position.',
    'Die Zeiten der Ausgangssperre müssen die Form HH:MM haben.': 'The curfew times must be of the form HH:MM.',
    'Die Fenster der Ausgangssperre müssen die Form HH:MM bis HH:MM haben.': 'The curfew windows must be of the form HH:MM to HH:MM.',
    'Unbekannter Befehl.': 'Unknown command.',
    'Die Liste der Tags ist zu lang.': 'The list of tags is too long.',
    'Einen Hub der Liste wählen.': 'Choose a hub of the list.',
    'Die Adresse muss aus 16 Hexziffern bestehen.': 'The address must be 16 hex digits.',
    'Ein oder aus wählen.': 'Choose on or off.',
    'Zuerst ein Hub-Passwort setzen': 'Set a hub password first',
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

// The page itself: runs once the page is there. The menu (menu.js) changes the language.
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
})();
