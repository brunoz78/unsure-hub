// ---- languages ----
// L(german, english) and LANG come from lang.js. A firmware older than these pages does not serve
// it: they are then in German.
if (!window.L) {
    window.LANG = 'de';
    window.L = german => german;
}

// The hub sends its states in English, as in the API and over MQTT, where Home Assistant relies on
// them: they are translated here, for display in German only. A text without a translation is shown
// as it is.

const LOCK_DE = {Unlocked: 'Entriegelt', 'Keep In': 'Nur hinein', 'Keep Out': 'Nur hinaus', Locked: 'Verriegelt',
    Curfew: 'Ausgangssperre', Unknown: 'unbekannt'};
const ACCESS_DE = {Unlocked: 'Frei', 'Indoor only': 'Nur drinnen', 'Keep Out': 'Nur hinaus', Locked: 'Gesperrt'};
const LOCATION_DE = {inside: 'drinnen', outside: 'draussen', unknown: 'unbekannt'};
const DIRECTION_EN = {in: 'came in', out: 'went out'};
const ROLE_DE = {flap: 'Klappe', hub: 'Hub', unknown: 'unbekannt'};
const DIRECTION_DE = {in: 'kam herein', out: 'ging hinaus', 'came in': 'kam herein', 'went out': 'ging hinaus',
    'tried to go out': 'wollte hinaus', 'looked in': 'schaute herein', 'did not go out': 'ging nicht hinaus',
    'did not come in': 'kam nicht herein', 'did not go through': 'ging nicht hindurch'};

const TEXTS_DE = {
    // commands
    idle: 'bereit', acked: 'von der Klappe empfangen', transmitted: 'gesendet', confirmed: 'bestätigt',
    'curfew on': 'Ausgangssperre ein',
    'sending curfew times': 'sendet die Zeiten der Ausgangssperre',
    'curfew times written': 'Zeiten der Ausgangssperre geschrieben',
    'sent, waiting for the flap': 'gesendet, wartet auf die Klappe',
    'acknowledged by the flap': 'von der Klappe bestätigt',
    // why they fail
    'the flap has a new session: capture its key in listening mode':
        'die Klappe hat eine neue Sitzung, deren Schlüssel noch fehlt (siehe Schlüsselsuche)',
    'no command key for the session of the flap': 'für die Sitzung der Klappe fehlt der Befehlsschlüssel',
    'no command key: capture it in listening mode': 'der Befehlsschlüssel fehlt noch (siehe Schlüsselsuche)',
    'the clock is not synchronised': 'die Uhr des Hubs ist nicht gestellt',
    'another command is waiting': 'ein anderer Befehl ist noch unterwegs',
    'a lock command takes priority': 'ein Befehl zur Verriegelung hat Vorrang',
    'waiting for key verification': 'der Schlüssel ist noch nicht geprüft',
    'session key not set on the radio': 'der Sitzungsschlüssel fehlt im Funkteil',
    'the radio cannot send them now': 'das Funkteil kann sie gerade nicht senden',
    'no answer from the flap': 'keine Antwort der Klappe',
    'timeout waiting for flap': 'die Klappe hat nicht rechtzeitig geantwortet',
    'the flap reported another access': 'die Klappe meldete ein anderes Recht',
    'the flap has not told where it keeps this chip': 'die Klappe hat nicht gemeldet, wo sie diesen Chip speichert',
    'the hub is in listening mode': 'der Hub ist im Mithörmodus',
    // chips
    reading: 'liest',
    'interrupted by a command, to be read again': 'von einem Befehl unterbrochen, wird nochmals gelesen',
    // key search
    'not needed': 'nicht nötig', done: 'abgeschlossen', 'about to start': 'beginnt gleich',
    'waiting for a first report: use the flap once': 'wartet auf eine erste Meldung: Türchen einmal bewegen',
    'waiting for the flap to be used': 'wartet, bis das Türchen bewegt wird',
    'key learnt before: checked at the next use of the flap':
        'Schlüssel schon bekannt: wird beim nächsten Bewegen des Türchens geprüft',
    'request accepted, waiting for the answer': 'Anfrage angenommen, wartet auf die Antwort',
    'asking for the memory of the flap': 'fragt den Speicher der Klappe ab',
    'key found, setting the clock of the flap': 'Schlüssel gefunden, stellt die Uhr der Klappe',
    'stopped without finding the key': 'beendet, ohne den Schlüssel zu finden',
    // curfew memory and its key
    'reading the flap\'s memory...': 'liest den Speicher der Klappe…',
    'queued: another command is in the way, retrying once it is done':
        'wartet: ein anderer Befehl ist unterwegs, danach geht es weiter',
    'waiting for a session whose key covers all windows':
        'wartet auf eine Sitzung, deren Schlüssel für alle Fenster reicht',
    'no session gave a key covering all windows in ten minutes':
        'in zehn Minuten fand sich kein Schlüssel, der für alle Fenster reicht',
    'the flap\'s curfew is not the one given, nothing written':
        'die Ausgangssperre der Klappe ist nicht die angegebene, nichts geschrieben',
    'give the windows the flap holds first (resolve)':
        'zuerst die Fenster angeben, die in der Klappe stehen (Schlüssel ermitteln)',
    'a window cannot start and end at the same time': 'ein Fenster darf nicht zur gleichen Zeit beginnen und enden',
    'two windows overlap or coincide': 'zwei Fenster überschneiden sich oder sind gleich',
    'acknowledged; the reading is too short to confirm it': 'angenommen; das Gelesene ist zu kurz, um es zu bestätigen',
    'confirmed in the flap\'s memory': 'im Speicher der Klappe bestätigt',
    'acknowledged, but the flap\'s memory differs': 'angenommen, aber im Speicher der Klappe steht etwas anderes',
    'disagreed with what the flap already confirmed -- wrong table?':
        'widerspricht dem, was die Klappe schon bestätigt hat: falsche Tabelle?',
    'nothing more to solve from this reading': 'daraus lässt sich nichts weiter ermitteln',
    'no curfew record found in this reading': 'darin wurde keine Ausgangssperre gefunden',
    'capture incomplete: a command, its report and its acknowledgement are needed':
        'Aufzeichnung unvollständig: nötig sind ein Befehl, seine Meldung und deren Bestätigung',
    'could not solve: the capture does not fit a command': 'nicht lösbar: Die Aufzeichnung passt zu keinem Befehl'
};

const named = names => name => LANG === 'de' ? names[name] ?? name : name;
const lockDe = named(LOCK_DE), accessDe = named(ACCESS_DE), locationDe = named(LOCATION_DE), roleDe = named(ROLE_DE);
const directionDe = name => (LANG === 'de' ? DIRECTION_DE : DIRECTION_EN)[name] ?? name;

// Texts with a part of their own, the most particular first.
const PATTERNS_DE = [
    [/^failed: (.+)$/, (m, why) => `fehlgeschlagen: ${de(why)}`],
    [/^timeout waiting for flap \((.+)\)$/, (m, mode) => `die Klappe hat nicht rechtzeitig geantwortet (${lockDe(mode)})`],
    [/^flap reported (.+) instead of (.+)$/, (m, is, wanted) => `die Klappe meldete ${lockDe(is)} statt ${lockDe(wanted)}`],
    [/^sending (Unlocked|Keep In|Keep Out|Locked|Curfew)$/, (m, mode) => `sendet ${lockDe(mode)}`],
    [/^sending (.+) (Unlocked|Indoor only|Keep Out|Locked)$/, (m, pet, access) => `sendet für ${pet}: ${accessDe(access)}`],
    [/^removing (.+) from the flap$/, (m, pet) => `entfernt ${pet} aus der Klappe`],
    [/^acknowledged at (.+)$/, (m, at) => `bestätigt um ${at}`],
    [/^(\d+) chips read(?: at (.+))?$/, (m, n, at) => `${n} Chip${n === '1' ? '' : 's'} gelesen${at ? ` um ${at}` : ''}`],
    [/^searching: request (\d+), round (\d+) of (\d+)$/, (m, n, round, rounds) => `sucht: Anfrage ${n} von 256, Runde ${round} von ${rounds}`],
    [/^reading the memory of the flap: place (\d+)$/, (m, place) => `liest den Speicher der Klappe: Platz ${place}`],
    [/^solved (\d+) more bytes? of the entries( from its own curfew write)?$/, (m, n, own) =>
        `${n} weitere${n === '1' ? 's Byte' : ' Bytes'} der Einträge ermittelt${own ? ', aus dem eigenen Schreibbefehl' : ''}`],
    [/^key known up to byte (\d+) of command type (\S+)$/, (m, n, type) => `Schlüssel bekannt bis Byte ${n} des Befehls ${type}`]
];

function de(text) {
    if (!text || LANG !== 'de') return text;
    if (Object.hasOwn(TEXTS_DE, text)) return TEXTS_DE[text];
    for (const [pattern, translate] of PATTERNS_DE) {
        const match = pattern.exec(text);
        if (match) return translate(...match);
    }
    return text;
}

// "Milo did not go out · 12:34": the name of the pet is kept as it is.
function eventDe(text) {
    if (LANG !== 'de') return text;
    const match = /^(.+?) (came in|went out|in|out|tried to go out|looked in|did not go out|did not come in|did not go through)( · .+)?$/
        .exec(text ?? '');
    if (!match) return text;
    return `${match[1] === 'A pet' ? 'Ein Tier' : match[1]} ${DIRECTION_DE[match[2]]}${match[3] ?? ''}`;
}

function setText(id, value) {
    document.getElementById(id).textContent = value ?? '-';
}

// Fills a scrolling pane whose newest line is its last, and keeps that line in view -- unless the
// reader has scrolled up, which is left alone.
function setPane(id, value) {
    const pane = document.getElementById(id);
    const at_end = pane.scrollHeight - pane.scrollTop - pane.clientHeight < 24;
    setText(id, value);
    if (at_end) pane.scrollTop = pane.scrollHeight;
}

function setConnection(ok, text) {
    document.getElementById('connection').className = 'badge ' + (ok ? 'on' : 'off');
    setText('connection-text', text);
}

// Whether the hub hears the flap itself: MQTT says nothing about that. While listening, the flap is
// connected to the other hub.
function showFlapLink(s) {
    const heard = typeof s.signal === 'number';
    const badge = document.getElementById('flap-link');
    badge.hidden = false;
    badge.className = 'badge ' + (heard ? 'on' : 'off');
    setText('flap-link-text', s.listening
        ? heard ? L('Klappe hörbar', 'Flap heard') : L('Klappe nicht hörbar', 'Flap not heard')
        : heard ? L('Klappe verbunden', 'Flap connected') : L('Klappe nicht verbunden', 'Flap not connected'));
}

const MQTT_TEXT = {
    connected: L('MQTT verbunden', 'MQTT connected'),
    disconnected: L('MQTT getrennt', 'MQTT disconnected'),
    not_configured: L('MQTT nicht eingerichtet', 'MQTT not configured')
};

function flapClockText(clock, records) {
    if (clock.synced_at) return L(`gestellt um ${clock.synced_at}`, `set at ${clock.synced_at}`);
    if (clock.key_proven) return L('wird demnächst gestellt', 'to be set soon');
    // such a flap does not send the reports the key of its clock is learnt from
    if (records) return L('wird gestellt, wenn die Klappe neu startet', 'set when the flap restarts');
    return L('wartet auf genügend stündliche Meldungen der Uhr (bis zu 9 Stunden)', 'waiting for enough hourly clock reports (up to 9 hours)');
}

// key.ready already means key.session matches the flap's current one (flap_command_key_ready).
// capture (capture.h) is the *deeper* key, reaching past this one (needed for the curfew): it
// only ever arms once this key is ready (bridge_tick), so its progress belongs on this same line.
function commandKeyText(key, session, capture, listening) {
    if (!key) return L('keiner: Manche Klappen brauchen ihn, siehe Schlüsselsuche', 'none: some flaps need one, see Key search');
    if (!key.ready) {
        const now = session ? session.id : L('unbekannt', 'unknown');
        return L(`passt nicht: gehört zu Sitzung ${key.session}, die Klappe hat jetzt ${now} (siehe Schlüsselsuche)`, `does not fit: for session ${key.session}, the flap now has ${now} (see Key search)`);
    }
    if (!listening) return L('bereit', 'ready');
    if (capture.armed) return L(`bereit, zeichnet den Schlüssel der Ausgangssperre auf: ${capture.frames.length} behalten (3 nötig)`, `ready, capturing the curfew key: ${capture.frames.length} kept (3 needed)`);
    if (capture.frames.length) return L('bereit, Schlüssel der Ausgangssperre aufgezeichnet', 'ready, curfew key captured');
    return L('bereit', 'ready');
}

// Buttons telling where a pet is, when it did not use the flap.
function positionForm(pet) {
    const button = (name, label) => element('button', {type: 'submit', name, value: pet.slot,
        className: 'btn btn-light btn-small' + (pet.location === name ? ' active' : '')}, label);
    return element('form', {method: 'POST', action: '/location'},
        button('inside', L('Drinnen', 'Inside')), button('outside', L('Draussen', 'Outside')));
}

const ACCESS_NAMES = ['Unlocked', 'Indoor only', 'Keep Out', 'Locked'];

// The list changing what a flap using records lets a pet do, showing its current access.
function accessForm(pet, ready) {
    const known = pet.access !== null;
    const select = element('select', {name: 'access', required: true, disabled: !known || !ready, ariaLabel: L(`Recht von ${pet.name}`, `Access of ${pet.name}`)},
        ...ACCESS_NAMES.map(name => element('option', {value: name, selected: pet.access === name}, accessDe(name))));
    const button = element('button', {type: 'submit', name: 'pet', value: pet.slot, disabled: !known || !ready,
        className: 'btn btn-light btn-small'}, L('Setzen', 'Set'));
    button.dataset.pet = pet.name;
    return element('form', {method: 'POST', action: '/command',
        title: known ? '' : L('Die Klappe hat nicht gemeldet, wo sie diesen Chip speichert', 'The flap has not told where it keeps this chip')}, select, button);
}

// Takes the chip of a pet out of the memory of the flap.
function removeForm(pet, ready) {
    const button = element('button', {type: 'submit', name: 'remove', value: pet.slot, disabled: pet.access === null || !ready,
        className: 'btn btn-light btn-small btn-danger', title: L('Den Chip aus dem Speicher der Klappe löschen', 'Remove the chip from the memory of the flap')},
        L('Aus der Klappe entfernen', 'Remove from the flap'));
    button.dataset.pet = pet.name;
    return element('form', {method: 'POST', action: '/command'}, button);
}

// The name of a pet, in a field changing it.
function nameForm(pet) {
    const button = element('button', {type: 'submit', className: 'btn btn-light btn-small'}, L('Speichern', 'Save'));
    button.dataset.pet = pet.name;
    return element('form', {method: 'POST', action: '/pets'},
        element('input', {type: 'hidden', name: 'slot', value: pet.slot}),
        element('input', {name: 'name', defaultValue: pet.name, maxLength: 31, ariaLabel: L('Name des Tiers', 'Name of the pet'),
            title: L('Name des Tiers; leer speichern, um das Tier zu vergessen', 'Name of the pet; save it empty to forget the pet')}),
        button);
}

// Whether the flap holds the chip of a pet: 'yes', 'no' if the last reading did not find it, else
// 'reading' or 'unread'. The hub keeps a pet, and where it was, after the flap forgot its chip.
function learned(pet, s) {
    if (pet.access !== null) return 'yes';
    if (s.chip_reading === 'reading') return 'reading';
    return pet.chip && /^\d+ chips? read/.test(s.chip_reading ?? '') ? 'no' : 'unread';
}

const LEARNED_TEXTS = {
    yes: L('in der Klappe angelernt', 'learned by the flap'),
    no: L('nicht angelernt', 'not learned'),
    reading: L('Klappe wird gelesen…', 'reading the flap…'),
    unread: L('in der Klappe noch nicht gelesen', 'not read from the flap yet')
};

// A pet: its position and, for a flap using records, its access, each with the controls changing
// it; what is seldom needed is folded.
function petCard(pet, s) {
    const key = s.command_key;
    const label = text => element('div', {className: 'label'}, text);
    const card = element('div', {className: 'pet'},
        element('div', {className: 'pet-head'}, element('span', {}, pet.name),
            element('span', {className: `place ${pet.location}`}, locationDe(pet.location))));
    const state = key && learned(pet, s);
    if (key) card.append(element('div', {className: `learned ${state}`,
        title: state === 'no' ? L('Beim letzten Auslesen der Klappe nicht gefunden', 'Not found by the last reading of the flap') : ''}, LEARNED_TEXTS[state]));
    card.append(label(L('Aufenthaltsort', 'Position')), positionForm(pet));
    if (state === 'no') card.append(element('div', {className: 'muted teach'},
        L('Zum Anlernen die Taste «Haustier hinzufügen» an der Klappe einmal kurz drücken.', 'To teach the flap this pet, press its «add pet» button once, briefly.')));
    else if (key) card.append(label(L(`Recht${pet.access === null ? ': unbekannt' : ''}`, `Access${pet.access === null ? ': unknown' : ''}`)), accessForm(pet, key.ready));
    const more = element('details', {}, element('summary', {}, L('Name und Chip', 'Name and chip')), nameForm(pet));
    if (pet.chip) more.append(element('div', {className: 'muted'}, `Chip ${pet.chip}`));
    if (key) more.append(removeForm(pet, key.ready));
    card.append(more);
    return card;
}

let shownPets = '';

// Rebuilt only on a change, so that a button is not replaced while being pressed.
function showPets(s) {
    const list = document.getElementById('pets');
    const states = s.command_key ? s.pets.map(pet => learned(pet, s)) : [];
    const count = states.filter(state => state === 'yes').length;
    setText('pets-summary', !s.pets.length ? '' : L(`· ${s.pets.length} Tier${s.pets.length === 1 ? '' : 'e'}`, `· ${s.pets.length} pet${s.pets.length === 1 ? '' : 's'}`)
        + (states.every(state => state === 'yes' || state === 'no') && states.length ? L(`, ${count} angelernt`, `, ${count} learned`) : ''));
    const content = JSON.stringify([s.pets, s.command_key, states]);
    if (content === shownPets || list.contains(document.activeElement)) return;
    shownPets = content;
    if (s.pets.length) list.replaceChildren(...s.pets.map(pet => petCard(pet, s)));
    else list.replaceChildren(element('div', {className: 'empty'}, L('Noch kein Tier: Sie erscheinen, sobald die Klappe sie meldet', 'No pet yet: they show up once the flap tells about them')));
}

let shownTimes;     // the curfew times (register flap) last put in their fields
let shownMemory;    // the curfew memory (records flap) last put in its fields, see showCurfewMemory
let curfewMemoryUnknown = [0, 1, 2, 3];    // windows never fully read, as of the last status

// The curfew. For a flap using records it is that of the hub, which changes the lock mode at the
// times of up to four windows. A flap keeping its own, in registers, has one window, written to it
// as soon as saved.
function showCurfew(s, ready) {
    const {enabled, lock_at, unlock_at, more, flap} = s.curfew;
    const byHub = !!s.command_key;
    // a window with the same time twice is never in: shown as empty
    const windows = [lock_at !== unlock_at ? {lock_at, unlock_at} : null, ...(byHub ? more : [])];
    const form = document.getElementById('curfew-controls');
    form.hidden = false;
    form.querySelectorAll('.more-window').forEach(row => {
        row.hidden = !byHub;
        row.querySelectorAll('input').forEach(input => { input.disabled = !byHub; });
    });
    // the hub does without the first window, a flap keeping its own curfew does not
    form.elements.lock_at.required = form.elements.unlock_at.required = !byHub;
    // only on a change, so that times not yet saved are kept
    if (shownTimes !== JSON.stringify(windows)) {
        shownTimes = JSON.stringify(windows);
        windows.forEach((w, i) => {
            form.elements[i ? `w${i}l` : 'lock_at'].value = w?.lock_at ?? '';
            form.elements[i ? `w${i}u` : 'unlock_at'].value = w?.unlock_at ?? '';
        });
    }
    const button = document.getElementById('curfew-button');
    button.disabled = !ready && !enabled;
    button.value = enabled ? 'off' : 'on';
    button.formNoValidate = enabled;    // it can always be turned off
    button.textContent = enabled ? L('Ausgangssperre ausschalten und entriegeln', 'Disable curfew and unlock') : L('Ausgangssperre einschalten', 'Enable curfew');
    button.classList.toggle('active', enabled);
    setText('curfew-state', enabled ? L('ein', 'on') : L('aus', 'off'));
    setText('curfew-summary', L(`· ${enabled ? 'ein' : 'aus'}`, `· ${enabled ? 'on' : 'off'}`));
    setText('curfew-note', byHub ? L('In diesen Zeiten stellt der Hub die Klappe auf «Nur hinein», danach wieder auf «Entriegelt». '
        + 'Dafür muss er laufen und die Klappe hören: Fällt er aus, bleibt sie im letzten Modus.',
        'During these times the hub sets the flap to “Keep In”, and afterwards back to “Unlocked”. '
        + 'For that it has to run and hear the flap: if it fails, the flap stays in its last mode.')
        : L(`Die Klappe führt ihre eigene Ausgangssperre: Speichern schreibt diese Zeiten hinein${
        flap ? ` (dort steht ${flap.lock_at} bis ${flap.unlock_at})` : ''}.`,
        `The flap keeps its own curfew: saving writes these times to it${
        flap ? ` (it has ${flap.lock_at} to ${flap.unlock_at})` : ''}.`));
    document.getElementById('curfew-note').hidden = false;
}

// The curfew of a flap using records, read and written directly in its own memory
// (rec_read_curfew, rec_build_curfew): the table is both the display of the last reading and
// the form of what to write. verified[i] (curfew_write.verified) is whether window i would be
// written with the flap's real keystream rather than a guess past byte 24 -- see
// rec_curfew_entry_verified: a guessed window may be rejected, or applied with a wrong real
// time, by the flap.
function showCurfewMemory(s) {
    const form = document.getElementById('curfew-memory-controls');
    document.getElementById('curfew-memory-card').hidden = !s.command_key;
    if (!s.command_key) return;
    const windows = s.curfew_memory ?? [null, null, null, null];
    // a window not fully read (reach < 9, "on" null) is shown blank/off here: writing now would
    // send that, which may not be the flap's real curfew -- see the write confirmation below
    curfewMemoryUnknown = windows.map((w, i) => (w?.on ?? null) === null ? i : -1).filter(i => i >= 0);
    // only on a change, so that times not yet written are kept
    if (shownMemory !== JSON.stringify(windows)) {
        shownMemory = JSON.stringify(windows);
        windows.forEach((w, i) => {
            // <input type=time> needs a zero-padded hour too, or the browser drops the value
            form.elements[`ws${i}`].value = w?.start
                ? `${String(w.start.hour).padStart(2, '0')}:${String(w.start.minute).padStart(2, '0')}` : '';
            form.elements[`we${i}`].value = w?.end
                ? `${String(w.end.hour).padStart(2, '0')}:${String(w.end.minute).padStart(2, '0')}` : '';
            form.elements[`wo${i}`].checked = !!w?.on;
        });
    }
    const verified = s.curfew_write?.verified ?? [false, false, false, false];
    document.querySelectorAll('#curfew-memory-table tbody tr').forEach((row, i) => {
        row.lastElementChild.textContent = verified[i] ? L('geprüft', 'verified') : L('geraten', 'guessed');
        row.lastElementChild.classList.toggle('sure', verified[i]);
    });
    const ready = !!s.command_key.ready;
    document.getElementById('curfew-memory-read-button').disabled = !ready;
    // Only read when asked: opening the page sends nothing, which would ask for the password. A write
    // sends all four windows, so not before they were read.
    document.getElementById('curfew-memory-write-button').disabled = !ready || !s.curfew_memory;
    // both, each named: the outcome of a write is not that of a reading
    setText('curfew-memory-status', [
        s.curfew_write?.status && `${L('Schreiben', 'Write')}: ${de(s.curfew_write.status)}`,
        s.curfew_read_status && `${L('Auslesen', 'Read')}: ${de(s.curfew_read_status)}`
    ].filter(Boolean).join(' · '));
    const used = windows.filter(w => w?.on !== null && w?.on !== undefined).length;
    setText('curfew-memory-summary', L(`· ${used} Fenster gelesen`, `· ${used} window${used === 1 ? '' : 's'} read`));
}

// The first window of a table of curfew entries lacking a time, or null: to write, one left empty
// and off is unused; to resolve the key (prefix r), the times of every window are needed.
function curfewMissingTime(form, prefix) {
    const value = (letter, i) => form.elements[`${prefix}${letter}${i}`].value;
    const lacks = i => !value('s', i) || !value('e', i);
    const unused = i => prefix === 'w' && !value('s', i) && !value('e', i) && !form.elements[`wo${i}`].checked;
    return [0, 1, 2, 3].find(i => lacks(i) && !unused(i)) ?? null;
}

// Same rule the flap itself (and the official hub) enforces: no two "on" windows may overlap
// or coincide, wrapping at midnight (23:00-05:00 is 23:00-24:00 plus 00:00-05:00). Checked here
// too, against the rejection flap_write_curfew_memory would send back, so a mistake does not
// need a round trip to be caught. null if entries are fine, else why not.
function curfewOverlapError(form) {
    const minutes = hhmm => { const [h, m] = (hhmm || '0:00').split(':').map(Number); return h * 60 + m; };
    const on = [0, 1, 2, 3].map(i => form.elements[`wo${i}`].checked);
    const start = [0, 1, 2, 3].map(i => minutes(form.elements[`ws${i}`].value));
    const end = [0, 1, 2, 3].map(i => minutes(form.elements[`we${i}`].value));
    const ranges = i => end[i] > start[i] ? [[start[i], end[i]]] : [[start[i], 1440], [0, end[i]]];
    for (let i = 0; i < 4; i++) {
        if (!on[i]) continue;
        if (start[i] === end[i]) return L(`Fenster ${i} darf nicht zur gleichen Zeit beginnen und enden`, `window ${i} cannot start and end at the same time`);
        for (let j = i + 1; j < 4; j++) {
            if (on[j] && ranges(i).some(([as, ae]) => ranges(j).some(([bs, be]) => as < be && bs < ae))) {
                return L(`die Fenster ${i} und ${j} überschneiden sich oder sind gleich`, `windows ${i} and ${j} overlap or coincide`);
            }
        }
    }
    return null;
}

document.getElementById('curfew-memory-controls').addEventListener('submit', event => {
    if (event.submitter?.value !== 'write') return;
    const missing = curfewMissingTime(event.target, 'w');
    if (missing !== null) {
        alert(L(`Bei Fenster ${missing} fehlt Beginn oder Ende. Ein unbenutztes Fenster ganz leer lassen, ohne «Aktiv».`,
            `Window ${missing} has no start or no end. Leave an unused window entirely empty, without “On”.`));
        event.preventDefault();
        return;
    }
    const overlap = curfewOverlapError(event.target);
    if (overlap) {
        alert(L(`Schreiben nicht möglich: ${overlap}.`, `Cannot write: ${overlap}.`));
        event.preventDefault();
        return;
    }
    if (!curfewMemoryUnknown.length) return;
    const list = curfewMemoryUnknown.join(', ');
    const many = curfewMemoryUnknown.length > 1;
    if (!confirm(L(`Fenster ${list} ${many ? 'wurden' : 'wurde'} nie vollständig gelesen: Schreiben sendet ${
            many ? 'sie' : 'es'} so, wie es das Formular jetzt zeigt (leer = aus). `
            + 'Das entspricht vielleicht nicht der echten Ausgangssperre der Klappe. Trotzdem fortfahren?',
            `Window${many ? 's' : ''} ${list} ${many ? 'were' : 'was'} never fully read: writing sends ${
            many ? 'them' : 'it'} as the form shows now (blank = off). `
            + 'That may not be the real curfew of the flap. Continue anyway?'))) {
        event.preventDefault();
    }
});

document.getElementById('curfew-resolve-controls').addEventListener('submit', event => {
    const missing = curfewMissingTime(event.target, 'r');
    if (missing === null) return;
    alert(L(`Bei Fenster ${missing} fehlt Beginn oder Ende. Um den Schlüssel zu ermitteln, braucht es die echten Zeiten aller `
        + 'vier Fenster, auch der ausgeschalteten.',
        `Window ${missing} has no start or no end. Resolving the key takes the real times of all four windows, those `
        + 'switched off included.'));
    event.preventDefault();
});

document.getElementById('curfew-controls').addEventListener('submit', event => {
    const inputs = [...event.target.querySelectorAll('#curfew-table input:enabled')];
    if (event.submitter?.value === 'off') {
        // alone, without the times: one left incomplete must not keep it from being turned off
        inputs.forEach(input => { input.disabled = true; });
        setTimeout(() => inputs.forEach(input => { input.disabled = false; }));
        return;
    }
    const row = [...event.target.querySelectorAll('#curfew-table tbody tr:not([hidden])')].findIndex(tr => {
        const [from, to] = tr.querySelectorAll('input');
        return !from.value !== !to.value || (from.value && from.value === to.value);
    });
    if (row < 0) {
        if (event.submitter?.value !== 'on' || inputs.some(input => input.value)) return;
        alert(L('Zum Einschalten braucht es mindestens ein Fenster mit Zeiten.', 'Enabling it takes at least one window with times.'));
        event.preventDefault();
        return;
    }
    alert(L(`Fenster ${row + 1} braucht zwei verschiedene Zeiten, oder es bleibt ganz leer.`,
        `Window ${row + 1} takes two different times, or is left entirely empty.`));
    event.preventDefault();
});

document.getElementById('curfew-table').addEventListener('click', event => {
    if (!event.target.classList.contains('clear')) return;
    event.target.closest('tr').querySelectorAll('input').forEach(input => { input.value = ''; });
});

// What each mode does, and the look of its icon.
const LOCK_LOOK = {
    Unlocked: ['open', L('Angelernte Tiere kommen hinein und hinaus', 'Known pets come in and go out')],
    'Keep In': ['part', L('Tiere kommen herein, aber nicht hinaus', 'Pets come in but cannot go out')],
    'Keep Out': ['part', L('Tiere kommen hinaus, aber nicht herein', 'Pets go out but cannot come in')],
    Locked: ['shut', L('Kein Tier kommt hindurch', 'No pet can pass')]
};

// The lock mode, and the buttons changing it.
function showLock(s, ready) {
    // during the curfew of the hub, the mode the flap is in too
    setText('lock-mode', s.lock_mode === s.flap_mode ? lockDe(s.lock_mode)
        : `${lockDe(s.lock_mode)} (${lockDe(s.flap_mode)})`);
    const [look, help] = LOCK_LOOK[s.flap_mode] ?? ['', ''];
    const icon = document.getElementById('lock-icon');
    icon.className = `state-icon ${look}`;
    icon.querySelector('use').setAttribute('href', look === 'open' ? '#i-unlock' : '#i-lock');
    setText('lock-help', help);
    document.querySelectorAll('#lock-controls button').forEach(button => {
        const current = button.value === s.lock_mode;
        button.disabled = !ready;
        button.classList.toggle('active', current);
        button.setAttribute('aria-pressed', current);
    });
}

function showBattery(battery) {
    setText('battery', battery ? `${battery.pct} % · ${battery.volts.toFixed(2)} V` : L('wartet', 'waiting'));
    const meter = document.getElementById('battery-meter');
    meter.hidden = !battery;
    meter.classList.toggle('low', !!battery && battery.pct <= 25);
    meter.firstElementChild.style.width = `${battery?.pct ?? 0}%`;
}

// How strongly the hub receives the flap, in dBm: the closer to 0, the better.
function showSignal(dbm) {
    const known = typeof dbm === 'number';
    const quality = dbm >= -65 ? L('sehr gut', 'very good') : dbm >= -75 ? L('gut', 'good') : dbm >= -85 ? L('knapp', 'weak') : L('unzuverlässig', 'unreliable');
    setText('signal', known ? `${dbm} dBm · ${quality}` : L('keine Verbindung', 'no connection'));
    const meter = document.getElementById('signal-meter');
    meter.hidden = !known;
    meter.classList.toggle('low', known && dbm < -75);
    meter.firstElementChild.style.width = `${known ? Math.max(4, Math.min(100, (dbm + 95) * 2)) : 0}%`;
}

// The session of the flap, and the state of its register key where one is expected.
function sessionText(session, records) {
    if (!session) return L('wartet auf die Klappe', 'waiting for the flap');
    const state = session.verified ? L('Schlüssel geprüft', 'key verified') : records ? '' : L('Schlüssel noch nicht geprüft', 'key not verified yet');
    return [`${session.id}${state ? ' - ' + state : ''}`, L(`Schlüssel ${session.key}`, `key ${session.key}`)].join(', ');
}

// A flap using records only takes commands while the key of its session is known.
function showControls(s) {
    const ready = !s.command_key || s.command_key.ready;
    showLock(s, ready);
    showCurfew(s, ready);
    // only a flap using records tells its chips
    document.getElementById('chip-controls').hidden = !s.command_key;
    const reading = s.chip_reading === 'reading';
    document.getElementById('chips-button').disabled = !s.command_key?.ready || reading;
    setText('chips-state', reading ? L('liest, dauert einige Minuten', 'reading, takes a few minutes')
        : de(s.chip_reading) ?? L('werden gelesen, wenn sich die Klappe verbindet', 'read when the flap connects'));
    document.getElementById('time-controls').hidden = !s.command_key;
    document.getElementById('clock-title').hidden = !s.command_key;
    document.getElementById('time-button').disabled = !s.command_key?.ready;
    document.getElementById('time-offset').disabled = !s.command_key?.ready;
    setText('time-state', de(s.time_set) ?? L('sendet, was auch der andere Hub sendet: UTC, ohne Zeitzone', 'sends what the other hub sends too: UTC, without a time zone'));
    showCurfewMemory(s);
    // collapsed by default (no "open" attribute, see restoreViewState), not hidden: whether
    // there is still something to solve is not a reason to take the option away
    document.getElementById('curfew-resolve-button').disabled = !s.command_key?.ready;
    setText('curfew-resolve-state', de(s.curfew_resolve_status)
        ?? L('die echte Ausgangssperre der Klappe eintippen, um mehr vom Schlüssel zu ermitteln', 'type the real curfew of the flap, to find more of the key'));
    const clock = s.record_clock;
    document.getElementById('clock-state').hidden = !clock;
    if (clock) {
        // a report reaches the hub a few seconds after the flap writes it: the flap then seems behind
        const late = -clock.offset_s;
        setText('clock-state', L(`Uhr der Klappe in ihrer letzten Meldung: ${clock.utc} UTC, `, `Clock of the flap in its latest report: ${clock.utc} UTC, `)
            + (late >= 0 ? L(`${late} s bevor der Hub sie hörte`, `${late} s before the hub heard it`) : L(`${-late} s nachdem der Hub sie hörte`, `${-late} s after the hub heard it`)));
    }
}

function element(tag, attributes, ...children) {
    const node = Object.assign(document.createElement(tag), attributes);
    node.append(...children);
    return node;
}

// A chip that no pet has: a new one read from the flap, or that of a forgotten pet. Naming
// it adds the pet.
function chipRow(chip, label) {
    return element('form', {method: 'POST', action: '/pets', className: 'new-chip'},
        element('span', {}, `${label} ${chip}`),
        element('input', {type: 'hidden', name: 'chip', value: chip}),
        element('input', {name: 'name', placeholder: L('Name des Tiers', 'Name of the pet'), required: true, maxLength: 31}),
        element('button', {type: 'submit', className: 'btn btn-light btn-small'}, L('Dieses Tier hinzufügen', 'Add this pet')));
}

const shownChips = {};

// Rebuilt only on a change, and never while a name is being typed.
function showChips(id, chips, label) {
    const list = document.getElementById(id);
    const content = JSON.stringify(chips);
    if (content === shownChips[id] || list.contains(document.activeElement)) return;
    shownChips[id] = content;
    list.replaceChildren(...chips.map(chip => chipRow(chip, label)));
}

// A passage of the flap, with a list telling its direction where the hub cannot read it.
function passageRow(passage) {
    const who = passage.pet ?? L('Unbekannter Chip', 'Unknown chip');
    const record = passage.record > 1 ? `, Record ${passage.record}` : '';
    const direction = directionDe(passage.direction) ?? L('Richtung unbekannt', 'direction unknown');
    const row = element('div', {className: 'passage'},
        element('p', {}, element('time', {}, passage.time ?? '--:--:--'), element('strong', {}, who), direction),
        element('div', {className: 'muted code'}, `Chip ${passage.chip_number ?? passage.chip}, Code ${passage.code}${record}`));
    // the direction bytes of other records mean nothing: only those of a pet calibrate them
    if (passage.slot && !passage.direction) {
        const option = (value, label) => element('option', {value}, label);
        row.append(element('form', {method: 'POST', action: '/passage'},
            element('input', {type: 'hidden', name: 'id', value: passage.id}),
            element('select', {name: 'action', required: true, ariaLabel: L('Was das Tier getan hat', 'What the pet did')},
                element('option', {value: '', selected: true, disabled: true}, L('Was hat es getan?', 'What did it do?')),
                option('out', L('Es ging hinaus', 'It went out')), option('in', L('Es kam herein', 'It came in')),
                option('not-out', L('Es ging nicht hinaus', 'It did not go out')), option('not-in', L('Es kam nicht herein', 'It did not come in'))),
            element('button', {type: 'submit', className: 'btn btn-light btn-small'}, L('Setzen', 'Set'))));
    }
    return row;
}

let shownPassages = '';

// Rebuilt only on a change, and never while a direction is being told.
function showPassages(s) {
    const list = document.getElementById('passages');
    const content = JSON.stringify(s.passages);
    const chosen = [...list.querySelectorAll('select')].some(select => select.value);
    if (content === shownPassages || chosen || list.contains(document.activeElement)) return;
    shownPassages = content;
    if (s.passages.length) list.replaceChildren(...s.passages.map(passageRow));
    else list.textContent = L('Nichts seit dem Start des Hubs', 'Nothing since the hub started');
}

let listening = false;
let soon;    // the next refresh while a command is on its way

// One button posting a single field to /listen.
function listenButton(name, value, label, title) {
    return element('form', {method: 'POST', action: '/listen'},
        element('input', {type: 'hidden', name, value}),
        element('button', {type: 'submit', className: 'btn btn-light btn-small', title}, label));
}

let shownHeard = '';

// The radio address of this hub, and the addresses heard while listening.
function showHeard(s) {
    setText('hub-address', s.hub_address);
    setText('hub-address-note', s.hub_address_default ? L('(aus der MAC dieses Chips gebildet)', '(built from the MAC of this chip)') : L('(von einem anderen Hub übernommen)', '(taken from another hub)'));
    const reset = document.getElementById('hub-address-reset');
    reset.replaceChildren(...(s.hub_address_default ? [] : [listenButton('use', 'default', L('Neu bilden', 'Build it again'),
        L('Zurück zur Adresse aus der MAC dieses Chips', 'Back to the address built from the MAC of this chip'))]));
    const content = JSON.stringify([s.heard, s.listen_filter, s.hub_address]);
    const list = document.getElementById('heard');
    if (content === shownHeard || list.contains(document.activeElement)) return;
    shownHeard = content;
    document.getElementById('listen-filter').hidden = !s.heard.some(p => p.role === 'hub');
    const filter = document.getElementById('listen-filter-list');
    filter.replaceChildren(element('option', {value: 'all', selected: !s.listen_filter}, L('allen Hubs', 'all hubs')),
        ...s.heard.filter(p => p.role === 'hub').map(p =>
            element('option', {value: p.address, selected: p.address === s.listen_filter}, p.address)));
    if (!s.heard.length) {
        list.textContent = s.listening ? L('Noch nichts gehört', 'Nothing heard yet') : L('Mithören starten, um die gehörten Adressen zu sehen', 'Start listening to see the addresses heard');
        return;
    }
    const title = text => element('th', {}, text);
    const rows = s.heard.map(p => {
        const mine = p.address === s.hub_address;
        const actions = element('td', {});
        if (p.role === 'hub') {
            actions.append(listenButton('filter', p.address, L('Filtern', 'Filter'), L('Nur die Pakete dieses Hubs zeigen', 'Show only the frames of this hub')));
            if (!mine) actions.append(listenButton('use', p.address, L('Diese Adresse verwenden', 'Use this address'),
                L('Diese Adresse übernehmen, um seine Klappe ohne neues Koppeln zu übernehmen', 'Take this address, to take its flap over without pairing it')));
        }
        const row = element('tr', {}, element('td', {}, element('code', {}, p.address)),
            element('td', {}, roleDe(p.role) + (mine ? L(' (dieser Hub)', ' (this hub)') : '')), element('td', {}, String(p.frames)),
            element('td', {}, new Date(p.last * 1000).toLocaleTimeString()), actions);
        return row;
    });
    list.replaceChildren(element('table', {className: 'pets', id: 'heard-table'},
        element('thead', {}, element('tr', {}, title(L('Adresse', 'Address')), title(L('Erkannt als', 'Seen as')), title(L('Pakete', 'Frames')), title(L('Zuletzt', 'Last')), title(''))),
        element('tbody', {}, ...rows)));
}

// The last result of solving the curfew's deeper key (capture.h), if any: its progress now
// shows on the Command key line itself (commandKeyText), since one follows the other.
function showCapture(s) {
    const solved = document.getElementById('capture-solved');
    solved.hidden = !s.capture.solved;
    solved.textContent = de(s.capture.solved) ?? '';
}

function showListening(s) {
    const on = s.listening;
    const button = document.getElementById('listen-button');
    setText('listen-state', on ? L('hört mit, der Klappe wird nichts gesendet', 'listening, nothing is sent to the flap') : L('aus, dieser Hub antwortet der Klappe', 'off, this hub answers the flap'));
    setText('debug-summary', on ? L('· hört mit', '· listening') : '');
    button.value = on ? 'off' : 'on';
    button.textContent = on ? L('Mithören beenden', 'Stop listening') : L('Mithören starten', 'Start listening');
    button.disabled = false;
    // the log is the point of this mode: open it once, when the mode is first seen
    if (on && !listening) document.getElementById('debug').open = true;
    listening = on;
    showHeard(s);
    showCapture(s);
}

// The version, and when it was built, in the zone of the browser; a firmware older than these pages
// does not tell.
function firmwareText(s) {
    const built = new Date(s.firmware_built ?? NaN);
    if (isNaN(built)) return s.firmware;
    const at = built.toLocaleString(LANG === 'de' ? 'de-CH' : 'en-GB', { dateStyle: 'medium', timeStyle: 'short' });
    return `${s.firmware} · ${L('erstellt am', 'built on')} ${at}`;
}

function showStatus(s) {
    setConnection(s.mqtt === 'connected', MQTT_TEXT[s.mqtt]);
    showFlapLink(s);
    showListening(s);
    setText('firmware', firmwareText(s));
    setText('time', s.time ?? L('wartet auf NTP', 'waiting for NTP'));
    setText('session', sessionText(s.session, s.command_key));
    setText('flap-clock', flapClockText(s.flap_clock, s.command_key));
    setText('command-key', commandKeyText(s.command_key, s.session, s.capture, s.listening));
    setText('key-search', de(s.key_search) || '-');
    setText('command-status', de(s.command_status));
    showBattery(s.battery);
    showSignal(s.signal);
    setText('hub-summary', `· ${s.firmware}`);
    setText('last-event', eventDe(s.last_event));
    showPets(s);
    showControls(s);
    // a command is confirmed within seconds
    clearTimeout(soon);
    if (s.command_status.startsWith('sending')) soon = setTimeout(refreshStatus, 3000);
    showChips('new-chips', s.new_chips, L('Neuer Chip', 'New chip'));
    showPassages(s);
}

async function refreshStatus() {
    try {
        const response = await fetch('/api/status', {cache: 'no-store'});
        if (!response.ok) throw new Error(response.status);
        showStatus(await response.json());
    } catch (e) {
        setConnection(false, L('Hub nicht erreichbar', 'Hub unreachable'));
        document.getElementById('flap-link').hidden = true;    // not known
    }
}

function radioText(r) {
    if (!r.started) return L('Funk noch nicht gestartet (etwa 10 s nach der WLAN-Verbindung)', 'Radio not started yet (about 10 s after the Wi-Fi connection)');
    const signal = r.frames ? L(`, letztes Signal ${r.last_rssi} dBm`, `, last signal ${r.last_rssi} dBm`) : '';
    return L(`Kanal ${r.channel} - empfangen ${r.frames} (verworfen ${r.dropped})${signal} - `
        + `gesendet ${r.tx_done} (fehlgeschlagen ${r.tx_failed})`,
        `Channel ${r.channel} - received ${r.frames} (dropped ${r.dropped})${signal} - `
        + `sent ${r.tx_done} (failed ${r.tx_failed})`);
}

function logLine(line) {
    const count = line.count > 1 ? ` (x${line.count})` : '';
    return `${line.time ?? '--:--:--'}  ${line.text}${count}`;
}

// The hub only holds its latest lines: the page keeps all those it receives.
const MAX_LINES = 5000;
const kept = new Map();    // oldest first, by boot of the hub and line number
let lastBoot = null, nextLine = 0;

function keepLines(log) {
    const note = text => kept.set(`note:${log.boot}:${log.first}`, {text: `---- ${text} ----`, count: 1});
    if (log.boot !== lastBoot) {
        if (lastBoot !== null) note(L('Hub neu gestartet', 'hub restarted'));
        lastBoot = log.boot;
    } else if (log.first > nextLine) {
        note(L(`${log.first - nextLine} Zeilen verpasst`, `${log.first - nextLine} lines missed`));
    }
    // a line already received is updated in place: its count may have grown
    log.lines.forEach((line, i) => kept.set(`${log.boot}:${log.first + i}`, line));
    nextLine = log.first + log.lines.length;
    for (const key of kept.keys()) {
        if (kept.size <= MAX_LINES) break;
        kept.delete(key);
    }
}

const keptLines = () => Array.from(kept.values(), logLine);

function saveLog() {
    const file = new Blob([keptLines().join('\n') + '\n'], {type: 'text/plain'});
    const link = element('a', {href: URL.createObjectURL(file), download: 'unsure-hub-log.txt'});
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 10000);    // after the download started
}

const debug = document.getElementById('debug');
const logSection = document.getElementById('log-section');
const rawdumpSection = document.getElementById('rawdump-section');
let clearings = 0;    // a log requested before the latest clearing is out of date
let dumpClearings = 0;    // the same for the dump, whose request takes a while: it is streamed

function showLog() {
    setPane('log', keptLines().join('\n') || L('Noch nichts', 'Nothing yet'));
}

// Only fetched while actually shown (both the Debug panel and the Log section itself open):
// folding either one stops the traffic.
const logRoutineField = document.getElementById('log-routine');

async function refreshLog() {
    if (!debug.open || !logSection.open) return;
    const asked = clearings;
    try {
        const response = await fetch('/api/log', {cache: 'no-store'});
        if (!response.ok) throw new Error(response.status);
        const log = await response.json();
        if (asked !== clearings) return;
        // the time shows that the log is alive even when nothing new arrives
        setText('radio', `${radioText(log.radio)} - ${L('aktualisiert', 'updated')} ${new Date().toLocaleTimeString()}`);
        keepLines(log);
        showLog();
        // not while it is being typed in: the log is polled every few seconds
        if (document.activeElement !== logRoutineField) logRoutineField.value = log.routine ?? '';
    } catch (e) {
        setText('radio', L('Hub nicht erreichbar', 'Hub unreachable'));
    }
}

// The tags the log never keeps. Read back right after, since the hub puts the default list
// back for an empty field.
async function filterLog() {
    try {
        const response = await fetch('/log/filter', {method: 'POST',
            headers: {'Content-Type': 'application/x-www-form-urlencoded'},
            body: 'routine=' + encodeURIComponent(logRoutineField.value)});
        if (!response.ok) throw new Error(response.status);
    } catch (e) {
        alert(L('Die Tags liessen sich nicht speichern.', 'The tags could not be saved.'));
        return;
    }
    logRoutineField.blur();    // else the read-back leaves what was typed in
    refreshLog();
}

// A frame built under heap pressure on the hub can come back with a field missing (seen: "tag"
// absent) rather than the whole request failing: never let one bad entry break the display or
// the save.
function rawdumpLine(f) {
    return `${f.time ?? '--:--:--'}  ${f.role ?? '?'}  ${(f.tag ?? '?').padEnd(10)}  ${f.hex ?? ''}`;
}

function saveRawdump() {
    const file = new Blob([lastRawdump.map(rawdumpLine).join('\n') + '\n'], {type: 'text/plain'});
    const link = element('a', {href: URL.createObjectURL(file), download: 'unsure-hub-rawdump.txt'});
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 10000);    // after the download started
}

// The hub's own ring: unlike the log, nothing is kept across a fetch -- the last 100 is all
// there ever is, oldest first, as the log and the saved file are.
let lastRawdump = [];

// Only fetched while actually shown (both the Debug panel and the Raw dump section itself open):
// folding either one stops the traffic.
const routineField = document.getElementById('rawdump-routine');

async function refreshRawdump() {
    if (!debug.open || !rawdumpSection.open) return;
    const asked = dumpClearings;
    try {
        const response = await fetch('/api/rawdump', {cache: 'no-store'});
        if (!response.ok) throw new Error(response.status);
        const dump = await response.json();
        if (asked !== dumpClearings) return;    // cleared while this one was on its way
        lastRawdump = dump.frames.slice();
        setPane('rawdump', lastRawdump.map(rawdumpLine).join('\n') || L('Noch nichts', 'Nothing yet'));
        // not while it is being typed in: the dump is polled every few seconds
        if (document.activeElement !== routineField) routineField.value = dump.routine ?? '';
    } catch (e) {
        setText('rawdump', L('Hub nicht erreichbar', 'Hub unreachable'));
    }
}

// The tags the dump never keeps. Read back right after, since the hub puts the default list
// back for an empty field.
async function filterRawdump() {
    try {
        const response = await fetch('/rawdump/filter', {method: 'POST',
            headers: {'Content-Type': 'application/x-www-form-urlencoded'},
            body: 'routine=' + encodeURIComponent(routineField.value)});
        if (!response.ok) throw new Error(response.status);
    } catch (e) {
        alert(L('Die Tags liessen sich nicht speichern.', 'The tags could not be saved.'));
        return;
    }
    routineField.blur();    // else the read-back leaves what was typed in
    refreshRawdump();
}

// Empties the ring of the hub, then what is shown: unlike the log, nothing else is kept here.
async function clearRawdump() {
    if (!confirm(L('Rohdaten leeren? Vorher speichern, um sie zu behalten.', 'Clear the raw data? Save them first to keep them.'))) return;
    try {
        const response = await fetch('/rawdump/clear', {method: 'POST'});
        if (!response.ok) throw new Error(response.status);
    } catch (e) {
        alert(L('Die Rohdaten liessen sich nicht leeren.', 'The raw data could not be cleared.'));
        return;
    }
    dumpClearings++;
    lastRawdump = [];
    setText('rawdump', L('Noch nichts', 'Nothing yet'));
    refreshRawdump();
}

// Empties the log of the hub, then the lines kept here: else the next request brings them back.
async function clearLog() {
    if (!confirm(L('Log leeren? Vorher speichern, um es zu behalten.', 'Clear the log? Save it first to keep it.'))) return;
    try {
        const response = await fetch('/log/clear', {method: 'POST'});
        if (!response.ok) throw new Error(response.status);
    } catch (e) {
        alert(L('Das Log liess sich nicht leeren.', 'The log could not be cleared.'));
        return;
    }
    clearings++;
    kept.clear();
    lastBoot = null;    // the lines cleared before they were received are not missed ones
    showLog();
    refreshLog();
}

debug.addEventListener('toggle', refreshLog);
debug.addEventListener('toggle', refreshRawdump);
logSection.addEventListener('toggle', refreshLog);
rawdumpSection.addEventListener('toggle', refreshRawdump);
document.getElementById('save-log').addEventListener('click', saveLog);
document.getElementById('save-rawdump').addEventListener('click', saveRawdump);
document.getElementById('clear-rawdump').addEventListener('click', clearRawdump);
document.getElementById('filter-rawdump').addEventListener('click', filterRawdump);
routineField.addEventListener('keydown', event => {
    if (event.key === 'Enter') filterRawdump();
});
document.getElementById('pets').addEventListener('submit', event => {
    const name = event.target.elements.namedItem('name');
    if (name && !name.value.trim()
        && !confirm(L(`${event.submitter.dataset.pet} vergessen, mit Name, Chip und Aufenthaltsort? Steht der Chip noch `
            + 'in der Klappe, kommt das Tier beim nächsten Lesen als neues Tier zurück.',
            `Forget ${event.submitter.dataset.pet}: its name, chip and position? If the chip is still in the flap, `
            + 'the next reading adds it back as a new pet.'))) {
        event.preventDefault();
    }
    if (event.submitter?.name === 'remove'
        && !confirm(L(`${event.submitter.dataset.pet} aus der Klappe entfernen? Der Chip wird aus ihrem Speicher gelöscht: Das Tier `
            + 'kann sie erst wieder benutzen, wenn es über ihre Taste neu angelernt ist. Hier bleibt es erhalten.',
            `Remove ${event.submitter.dataset.pet} from the flap? Its chip is deleted from the memory of the flap: the pet `
            + 'can only use it again once added with the button of the flap. It is kept here.'))) {
        event.preventDefault();
        return;
    }
    const select = event.target.elements.access;
    if ((select?.value === 'Keep Out' || select?.value === 'Locked')
        && !confirm(L(`${accessDe(select.value)} für ${event.submitter.dataset.pet}: Das Tier könnte ausgesperrt werden. Fortfahren?`, `${accessDe(select.value)} for ${event.submitter.dataset.pet}: it may be shut outside. Continue?`))) {
        event.preventDefault();
    }
});
document.getElementById('lock-controls').addEventListener('submit', event => {
    const mode = event.submitter?.value;
    if ((mode === 'Locked' || mode === 'Keep Out')
        && !confirm(L(`${lockDe(mode)}: Tiere, die draussen sind, kommen nicht mehr herein. Fortfahren?`, `${lockDe(mode)}: pets outside will not be able to come in. Continue?`))) {
        event.preventDefault();
    }
});
document.getElementById('clear-log').addEventListener('click', clearLog);
document.getElementById('filter-log').addEventListener('click', filterLog);
logRoutineField.addEventListener('keydown', event => {
    if (event.key === 'Enter') filterLog();
});
// Taking the address of a hub, or going back to the own one: that hub must stay unplugged
document.addEventListener('submit', event => {
    if (event.target.elements.use && !confirm(L('Die Klappe wird dieser Adresse antworten: Ist der andere Hub ausgesteckt?', 'The flap will answer to this address: is the other hub unplugged?'))) {
        event.preventDefault();
    }
});
document.getElementById('listen').addEventListener('submit', event => {
    if (listening && !confirm(L('Ist der andere Hub ausgesteckt? Dieser Hub antwortet der Klappe dann wieder.', 'Is the other hub unplugged? This one will answer the flap again.'))) {
        event.preventDefault();
    }
});
// The curfew-resolve table is never sent back by the hub (nothing of it is kept there): kept
// in the browser instead, so what was typed in survives a reload of the page.
const CURFEW_RESOLVE_STORAGE = 'curfewResolveTimes';

function curfewResolveFields() {
    return [...document.getElementById('curfew-resolve-table').querySelectorAll('input')];
}

function saveCurfewResolveTable() {
    const data = {};
    curfewResolveFields().forEach(input => {
        data[input.name] = input.type === 'checkbox' ? input.checked : input.value;
    });
    localStorage.setItem(CURFEW_RESOLVE_STORAGE, JSON.stringify(data));
}

function restoreCurfewResolveTable() {
    let saved;
    try { saved = JSON.parse(localStorage.getItem(CURFEW_RESOLVE_STORAGE)); } catch { saved = null; }
    if (!saved) return;
    curfewResolveFields().forEach(input => {
        if (!(input.name in saved)) return;
        if (input.type === 'checkbox') input.checked = saved[input.name];
        else input.value = saved[input.name];
    });
}

restoreCurfewResolveTable();
document.getElementById('curfew-resolve-table').addEventListener('input', saveCurfewResolveTable);

// Every button here is a plain form submit, reloading the page: remembers the scroll position
// and which <details> sections were open across that reload, so clicking one does not also
// throw the view back to the top with everything collapsed to its default.
function saveViewState() {
    sessionStorage.setItem('scrollY', String(window.scrollY));
    const open = [...document.querySelectorAll('details[id]')].filter(d => d.open).map(d => d.id);
    localStorage.setItem('openSections', JSON.stringify(open));
}
function restoreViewState() {
    let open;
    try { open = JSON.parse(localStorage.getItem('openSections')); } catch { open = null; }
    if (open) document.querySelectorAll('details[id]').forEach(d => { d.open = open.includes(d.id); });
    const y = sessionStorage.getItem('scrollY');
    if (y !== null) window.scrollTo(0, Number(y));
}
document.addEventListener('submit', saveViewState);
restoreViewState();

refreshStatus();
setInterval(refreshStatus, 10000);
setInterval(refreshLog, 3000);
setInterval(refreshRawdump, 3000);
