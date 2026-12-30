// ---- German ----
// The hub sends its states in English, as in the API and over MQTT, where Home Assistant relies on
// them: they are only translated here, for display. A text without a translation is shown as it is.

const LOCK_DE = {Unlocked: 'Entriegelt', 'Keep In': 'Nur hinein', 'Keep Out': 'Nur hinaus', Locked: 'Verriegelt',
    Curfew: 'Ausgangssperre', Unknown: 'unbekannt'};
const ACCESS_DE = {Unlocked: 'Frei', 'Indoor only': 'Nur drinnen', 'Keep Out': 'Nur hinaus', Locked: 'Gesperrt'};
const LOCATION_DE = {inside: 'drinnen', outside: 'draussen', unknown: 'unbekannt'};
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

const lockDe = name => LOCK_DE[name] ?? name;
const accessDe = name => ACCESS_DE[name] ?? name;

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
    if (!text) return text;
    if (Object.hasOwn(TEXTS_DE, text)) return TEXTS_DE[text];
    for (const [pattern, translate] of PATTERNS_DE) {
        const match = pattern.exec(text);
        if (match) return translate(...match);
    }
    return text;
}

// "Milo did not go out · 12:34": the name of the pet is kept as it is.
function eventDe(text) {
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

const MQTT_TEXT = {
    connected: 'MQTT verbunden',
    disconnected: 'MQTT getrennt',
    not_configured: 'MQTT nicht eingerichtet'
};

function flapClockText(clock, records) {
    if (clock.synced_at) return `gestellt um ${clock.synced_at}`;
    if (clock.key_proven) return 'wird demnächst gestellt';
    // such a flap does not send the reports the key of its clock is learnt from
    if (records) return 'wird gestellt, wenn die Klappe neu startet';
    return 'wartet auf genügend stündliche Meldungen der Uhr (bis zu 9 Stunden)';
}

// key.ready already means key.session matches the flap's current one (flap_command_key_ready).
// capture (capture.h) is the *deeper* key, reaching past this one (needed for the curfew): it
// only ever arms once this key is ready (bridge_tick), so its progress belongs on this same line.
function commandKeyText(key, session, capture, listening) {
    if (!key) return 'keiner: Manche Klappen brauchen ihn, siehe Schlüsselsuche';
    if (!key.ready) {
        const now = session ? session.id : 'unbekannt';
        return `passt nicht: gehört zu Sitzung ${key.session}, die Klappe hat jetzt ${now} (siehe Schlüsselsuche)`;
    }
    if (!listening) return 'bereit';
    if (capture.armed) return `bereit, zeichnet den Schlüssel der Ausgangssperre auf: ${capture.frames.length} behalten (3 nötig)`;
    if (capture.frames.length) return 'bereit, Schlüssel der Ausgangssperre aufgezeichnet';
    return 'bereit';
}

// Buttons telling where a pet is, when it did not use the flap.
function positionForm(pet) {
    const button = (name, label) => element('button', {type: 'submit', name, value: pet.slot,
        className: 'btn btn-light btn-small' + (pet.location === name ? ' active' : '')}, label);
    return element('form', {method: 'POST', action: '/location'},
        button('inside', 'Drinnen'), button('outside', 'Draussen'));
}

const ACCESS_NAMES = ['Unlocked', 'Indoor only', 'Keep Out', 'Locked'];

// The list changing what a flap using records lets a pet do, showing its current access.
function accessForm(pet, ready) {
    const known = pet.access !== null;
    const select = element('select', {name: 'access', required: true, disabled: !known || !ready, ariaLabel: `Recht von ${pet.name}`},
        ...ACCESS_NAMES.map(name => element('option', {value: name, selected: pet.access === name}, accessDe(name))));
    const button = element('button', {type: 'submit', name: 'pet', value: pet.slot, disabled: !known || !ready,
        className: 'btn btn-light btn-small'}, 'Setzen');
    button.dataset.pet = pet.name;
    return element('form', {method: 'POST', action: '/command',
        title: known ? '' : 'Die Klappe hat nicht gemeldet, wo sie diesen Chip speichert'}, select, button);
}

// Takes the chip of a pet out of the memory of the flap.
function removeForm(pet, ready) {
    const button = element('button', {type: 'submit', name: 'remove', value: pet.slot, disabled: pet.access === null || !ready,
        className: 'btn btn-light btn-small btn-danger', title: 'Den Chip aus dem Speicher der Klappe löschen'},
        'Aus der Klappe entfernen');
    button.dataset.pet = pet.name;
    return element('form', {method: 'POST', action: '/command'}, button);
}

// The name of a pet, in a field changing it.
function nameForm(pet) {
    const button = element('button', {type: 'submit', className: 'btn btn-light btn-small'}, 'Speichern');
    button.dataset.pet = pet.name;
    return element('form', {method: 'POST', action: '/pets'},
        element('input', {type: 'hidden', name: 'slot', value: pet.slot}),
        element('input', {name: 'name', defaultValue: pet.name, maxLength: 31, ariaLabel: 'Name des Tiers',
            title: 'Name des Tiers; leer speichern, um das Tier zu vergessen'}),
        button);
}

// A pet: its position and, for a flap using records, its access, each with the controls changing
// it; what is seldom needed is folded.
function petCard(pet, key) {
    const label = text => element('div', {className: 'label'}, text);
    const card = element('div', {className: 'pet'},
        element('div', {className: 'pet-head'}, element('span', {}, pet.name),
            element('span', {className: `place ${pet.location}`}, LOCATION_DE[pet.location] ?? pet.location)),
        label('Aufenthaltsort'), positionForm(pet));
    if (key) card.append(label(`Recht${pet.access === null ? ': unbekannt' : ''}`), accessForm(pet, key.ready));
    const more = element('details', {}, element('summary', {}, 'Name und Chip'), nameForm(pet));
    if (pet.chip) more.append(element('div', {className: 'muted'}, `Chip ${pet.chip}`));
    if (key) more.append(removeForm(pet, key.ready));
    card.append(more);
    return card;
}

let shownPets = '';

// Rebuilt only on a change, so that a button is not replaced while being pressed.
function showPets(s) {
    const list = document.getElementById('pets');
    setText('pets-summary', s.pets.length ? `· ${s.pets.length} Tier${s.pets.length === 1 ? '' : 'e'}` : '');
    const content = JSON.stringify([s.pets, s.command_key]);
    if (content === shownPets || list.contains(document.activeElement)) return;
    shownPets = content;
    if (s.pets.length) list.replaceChildren(...s.pets.map(pet => petCard(pet, s.command_key)));
    else list.replaceChildren(element('div', {className: 'empty'}, 'Noch kein Tier: Sie erscheinen, sobald die Klappe sie meldet'));
}

let shownTimes;     // the curfew times (register flap) last put in their fields
let shownMemory;    // the curfew memory (records flap) last put in its fields, see showCurfewMemory
let curfewMemoryReadOnce = false;    // one read fetched without being asked, see showCurfewMemory
let curfewMemoryUnknown = [0, 1, 2, 3];    // windows never fully read, as of the last status

// The curfew of a flap keeping its own, in registers: one window, written as soon as saved.
// A flap using records has its own card, showCurfewMemory: see showControls.
function showCurfew(s, ready) {
    document.getElementById('curfew-controls').hidden = !!s.command_key;
    if (s.command_key) return;
    const {enabled, lock_at, unlock_at, flap} = s.curfew;
    // a window with the same time twice is never in: shown as empty
    const w = lock_at !== unlock_at ? {lock_at, unlock_at} : null;
    const form = document.getElementById('curfew-controls');
    // only on a change, so that times not yet saved are kept
    if (shownTimes !== JSON.stringify(w)) {
        shownTimes = JSON.stringify(w);
        form.elements.lock_at.value = w ? w.lock_at : '';
        form.elements.unlock_at.value = w ? w.unlock_at : '';
    }
    const button = document.getElementById('curfew-button');
    button.disabled = !ready && !enabled;
    button.value = enabled ? 'off' : 'on';
    button.textContent = enabled ? 'Ausgangssperre ausschalten und entriegeln' : 'Ausgangssperre einschalten';
    button.classList.toggle('active', enabled);
    setText('curfew-state', enabled ? 'ein' : 'aus');
    setText('curfew-summary', `· ${enabled ? 'ein' : 'aus'}`);
    setText('curfew-note', `Die Klappe führt ihre eigene Ausgangssperre: Speichern schreibt diese Zeiten hinein${
        flap ? ` (dort steht ${flap.lock_at} bis ${flap.unlock_at})` : ''}.`);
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
    form.hidden = !s.command_key;
    document.getElementById('curfew-memory-help').hidden = !s.command_key;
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
        row.lastElementChild.textContent = verified[i] ? 'geprüft' : 'geraten';
        row.lastElementChild.classList.toggle('sure', verified[i]);
    });
    const ready = !!s.command_key.ready;
    document.getElementById('curfew-memory-read-button').disabled = !ready;
    document.getElementById('curfew-memory-write-button').disabled = !ready;
    setText('curfew-memory-status', de(s.curfew_write?.status ?? s.curfew_read_status) ?? '');
    const used = windows.filter(w => w?.on !== null && w?.on !== undefined).length;
    setText('curfew-summary', `· ${used} Fenster gelesen`);
    // fetched once, not a form submission: the table then fills in on its own at the next
    // status refresh, instead of starting blank and risking a write before it is read
    if (ready && !s.curfew_memory && !curfewMemoryReadOnce) {
        curfewMemoryReadOnce = true;
        fetch('/command', {method: 'POST', headers: {'Content-Type': 'application/x-www-form-urlencoded'},
            body: 'curfew_memory=read'});
    }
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
        if (start[i] === end[i]) return `Fenster ${i} darf nicht zur gleichen Zeit beginnen und enden`;
        for (let j = i + 1; j < 4; j++) {
            if (on[j] && ranges(i).some(([as, ae]) => ranges(j).some(([bs, be]) => as < be && bs < ae))) {
                return `die Fenster ${i} und ${j} überschneiden sich oder sind gleich`;
            }
        }
    }
    return null;
}

document.getElementById('curfew-memory-controls').addEventListener('submit', event => {
    if (event.submitter?.value !== 'write') return;
    const overlap = curfewOverlapError(event.target);
    if (overlap) {
        alert(`Schreiben nicht möglich: ${overlap}.`);
        event.preventDefault();
        return;
    }
    if (!curfewMemoryUnknown.length) return;
    const list = curfewMemoryUnknown.join(', ');
    if (!confirm(`Fenster ${list} ${
            curfewMemoryUnknown.length > 1 ? 'wurden' : 'wurde'} nie vollständig gelesen: Schreiben sendet ${
            curfewMemoryUnknown.length > 1 ? 'sie' : 'es'} so, wie es das Formular jetzt zeigt (leer = aus). ` +
            'Das entspricht vielleicht nicht der echten Ausgangssperre der Klappe. Trotzdem fortfahren?')) {
        event.preventDefault();
    }
});

document.getElementById('curfew-table').addEventListener('click', event => {
    if (!event.target.classList.contains('clear')) return;
    event.target.closest('tr').querySelectorAll('input').forEach(input => { input.value = ''; });
});

// What each mode does, and the look of its icon.
const LOCK_LOOK = {
    Unlocked: ['open', 'Angelernte Tiere kommen hinein und hinaus'],
    'Keep In': ['part', 'Tiere kommen herein, aber nicht hinaus'],
    'Keep Out': ['part', 'Tiere kommen hinaus, aber nicht herein'],
    Locked: ['shut', 'Kein Tier kommt hindurch']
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
    setText('battery', battery ? `${battery.pct} % · ${battery.volts.toFixed(2)} V` : 'wartet');
    const meter = document.getElementById('battery-meter');
    meter.hidden = !battery;
    meter.classList.toggle('low', !!battery && battery.pct <= 25);
    meter.firstElementChild.style.width = `${battery?.pct ?? 0}%`;
}

// The session of the flap, and the state of its register key where one is expected.
function sessionText(session, records) {
    if (!session) return 'wartet auf die Klappe';
    const state = session.verified ? 'Schlüssel geprüft' : records ? '' : 'Schlüssel noch nicht geprüft';
    return [`${session.id}${state ? ' - ' + state : ''}`, `Schlüssel ${session.key}`].join(', ');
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
    setText('chips-state', reading ? 'liest, dauert einige Minuten'
        : de(s.chip_reading) ?? 'werden gelesen, wenn sich die Klappe verbindet');
    document.getElementById('time-controls').hidden = !s.command_key;
    document.getElementById('clock-title').hidden = !s.command_key;
    document.getElementById('time-button').disabled = !s.command_key?.ready;
    document.getElementById('time-offset').disabled = !s.command_key?.ready;
    setText('time-state', de(s.time_set) ?? 'sendet, was auch der andere Hub sendet: UTC, ohne Zeitzone');
    showCurfewMemory(s);
    // collapsed by default (no "open" attribute, see restoreViewState), not hidden: whether
    // there is still something to solve is not a reason to take the option away
    document.getElementById('curfew-resolve-card').hidden = !s.command_key;
    document.getElementById('curfew-resolve-button').disabled = !s.command_key?.ready;
    setText('curfew-resolve-state', de(s.curfew_resolve_status)
        ?? 'die echte Ausgangssperre der Klappe eintippen, um mehr vom Schlüssel zu ermitteln');
    const clock = s.record_clock;
    document.getElementById('clock-state').hidden = !clock;
    if (clock) {
        // a report reaches the hub a few seconds after the flap writes it: the flap then seems behind
        const late = -clock.offset_s;
        setText('clock-state', `Uhr der Klappe in ihrer letzten Meldung: ${clock.utc} UTC, `
            + (late >= 0 ? `${late} s bevor der Hub sie hörte` : `${-late} s nachdem der Hub sie hörte`));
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
        element('input', {name: 'name', placeholder: 'Name des Tiers', required: true, maxLength: 31}),
        element('button', {type: 'submit', className: 'btn btn-light btn-small'}, 'Dieses Tier hinzufügen'));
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
    const who = passage.pet ?? 'Unbekannter Chip';
    const record = passage.record > 1 ? `, Record ${passage.record}` : '';
    const direction = DIRECTION_DE[passage.direction] ?? passage.direction ?? 'Richtung unbekannt';
    const row = element('div', {className: 'passage'},
        element('p', {}, element('time', {}, passage.time ?? '--:--:--'), element('strong', {}, who), direction),
        element('div', {className: 'muted code'}, `Chip ${passage.chip_number ?? passage.chip}, Code ${passage.code}${record}`));
    // the direction bytes of other records mean nothing: only those of a pet calibrate them
    if (passage.slot && !passage.direction) {
        const option = (value, label) => element('option', {value}, label);
        row.append(element('form', {method: 'POST', action: '/passage'},
            element('input', {type: 'hidden', name: 'id', value: passage.id}),
            element('select', {name: 'action', required: true, ariaLabel: 'Was das Tier getan hat'},
                element('option', {value: '', selected: true, disabled: true}, 'Was hat es getan?'),
                option('out', 'Es ging hinaus'), option('in', 'Es kam herein'),
                option('not-out', 'Es ging nicht hinaus'), option('not-in', 'Es kam nicht herein')),
            element('button', {type: 'submit', className: 'btn btn-light btn-small'}, 'Setzen')));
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
    else list.textContent = 'Nichts seit dem Start des Hubs';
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
    setText('hub-address-note', s.hub_address_default ? '(aus der MAC dieses Chips gebildet)' : '(von einem anderen Hub übernommen)');
    const reset = document.getElementById('hub-address-reset');
    reset.replaceChildren(...(s.hub_address_default ? [] : [listenButton('use', 'default', 'Neu bilden',
        'Zurück zur Adresse aus der MAC dieses Chips')]));
    const content = JSON.stringify([s.heard, s.listen_filter, s.hub_address]);
    const list = document.getElementById('heard');
    if (content === shownHeard || list.contains(document.activeElement)) return;
    shownHeard = content;
    document.getElementById('listen-filter').hidden = !s.heard.some(p => p.role === 'hub');
    const filter = document.getElementById('listen-filter-list');
    filter.replaceChildren(element('option', {value: 'all', selected: !s.listen_filter}, 'allen Hubs'),
        ...s.heard.filter(p => p.role === 'hub').map(p =>
            element('option', {value: p.address, selected: p.address === s.listen_filter}, p.address)));
    if (!s.heard.length) {
        list.textContent = s.listening ? 'Noch nichts gehört' : 'Mithören starten, um die gehörten Adressen zu sehen';
        return;
    }
    const title = text => element('th', {}, text);
    const rows = s.heard.map(p => {
        const mine = p.address === s.hub_address;
        const actions = element('td', {});
        if (p.role === 'hub') {
            actions.append(listenButton('filter', p.address, 'Filtern', 'Nur die Pakete dieses Hubs zeigen'));
            if (!mine) actions.append(listenButton('use', p.address, 'Diese Adresse verwenden',
                'Diese Adresse übernehmen, um seine Klappe ohne neues Koppeln zu übernehmen'));
        }
        const row = element('tr', {}, element('td', {}, element('code', {}, p.address)),
            element('td', {}, (ROLE_DE[p.role] ?? p.role) + (mine ? ' (dieser Hub)' : '')), element('td', {}, String(p.frames)),
            element('td', {}, new Date(p.last * 1000).toLocaleTimeString()), actions);
        return row;
    });
    list.replaceChildren(element('table', {className: 'pets', id: 'heard-table'},
        element('thead', {}, element('tr', {}, title('Adresse'), title('Erkannt als'), title('Pakete'), title('Zuletzt'), title(''))),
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
    setText('listen-state', on ? 'hört mit, der Klappe wird nichts gesendet' : 'aus, dieser Hub antwortet der Klappe');
    setText('debug-summary', on ? '· hört mit' : '');
    button.value = on ? 'off' : 'on';
    button.textContent = on ? 'Mithören beenden' : 'Mithören starten';
    button.disabled = false;
    // the log is the point of this mode: open it once, when the mode is first seen
    if (on && !listening) document.getElementById('debug').open = true;
    listening = on;
    showHeard(s);
    showCapture(s);
}

function showStatus(s) {
    setConnection(s.mqtt === 'connected', MQTT_TEXT[s.mqtt]);
    showListening(s);
    setText('firmware', s.firmware);
    setText('time', s.time ?? 'wartet auf NTP');
    setText('session', sessionText(s.session, s.command_key));
    setText('flap-clock', flapClockText(s.flap_clock, s.command_key));
    setText('command-key', commandKeyText(s.command_key, s.session, s.capture, s.listening));
    setText('key-search', de(s.key_search) || '-');
    setText('command-status', de(s.command_status));
    showBattery(s.battery);
    setText('hub-summary', `· ${s.firmware}`);
    setText('last-event', eventDe(s.last_event));
    showPets(s);
    showControls(s);
    // a command is confirmed within seconds
    clearTimeout(soon);
    if (s.command_status.startsWith('sending')) soon = setTimeout(refreshStatus, 3000);
    showChips('new-chips', s.new_chips, 'Neuer Chip');
    showPassages(s);
}

async function refreshStatus() {
    try {
        const response = await fetch('/api/status', {cache: 'no-store'});
        if (!response.ok) throw new Error(response.status);
        showStatus(await response.json());
    } catch (e) {
        setConnection(false, 'Hub nicht erreichbar');
    }
}

function radioText(r) {
    if (!r.started) return 'Funk noch nicht gestartet (etwa 10 s nach der WLAN-Verbindung)';
    const signal = r.frames ? `, letztes Signal ${r.last_rssi} dBm` : '';
    return `Kanal ${r.channel} - empfangen ${r.frames} (verworfen ${r.dropped})${signal} - `
        + `gesendet ${r.tx_done} (fehlgeschlagen ${r.tx_failed})`;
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
        if (lastBoot !== null) note('Hub neu gestartet');
        lastBoot = log.boot;
    } else if (log.first > nextLine) {
        note(`${log.first - nextLine} Zeilen verpasst`);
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
    setPane('log', keptLines().join('\n') || 'Noch nichts');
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
        setText('radio', `${radioText(log.radio)} - aktualisiert ${new Date().toLocaleTimeString()}`);
        keepLines(log);
        showLog();
        // not while it is being typed in: the log is polled every few seconds
        if (document.activeElement !== logRoutineField) logRoutineField.value = log.routine ?? '';
    } catch (e) {
        setText('radio', 'Hub nicht erreichbar');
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
        alert('Die Tags liessen sich nicht speichern.');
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
        setPane('rawdump', lastRawdump.map(rawdumpLine).join('\n') || 'Noch nichts');
        // not while it is being typed in: the dump is polled every few seconds
        if (document.activeElement !== routineField) routineField.value = dump.routine ?? '';
    } catch (e) {
        setText('rawdump', 'Hub nicht erreichbar');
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
        alert('Die Tags liessen sich nicht speichern.');
        return;
    }
    routineField.blur();    // else the read-back leaves what was typed in
    refreshRawdump();
}

// Empties the ring of the hub, then what is shown: unlike the log, nothing else is kept here.
async function clearRawdump() {
    if (!confirm('Rohdaten leeren? Vorher speichern, um sie zu behalten.')) return;
    try {
        const response = await fetch('/rawdump/clear', {method: 'POST'});
        if (!response.ok) throw new Error(response.status);
    } catch (e) {
        alert('Die Rohdaten liessen sich nicht leeren.');
        return;
    }
    dumpClearings++;
    lastRawdump = [];
    setText('rawdump', 'Noch nichts');
    refreshRawdump();
}

// Empties the log of the hub, then the lines kept here: else the next request brings them back.
async function clearLog() {
    if (!confirm('Log leeren? Vorher speichern, um es zu behalten.')) return;
    try {
        const response = await fetch('/log/clear', {method: 'POST'});
        if (!response.ok) throw new Error(response.status);
    } catch (e) {
        alert('Das Log liess sich nicht leeren.');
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
        && !confirm(`${event.submitter.dataset.pet} vergessen, mit Name, Chip und Aufenthaltsort? Steht der Chip noch `
            + 'in der Klappe, kommt das Tier beim nächsten Lesen als neues Tier zurück.')) {
        event.preventDefault();
    }
    if (event.submitter?.name === 'remove'
        && !confirm(`${event.submitter.dataset.pet} aus der Klappe entfernen? Der Chip wird aus ihrem Speicher gelöscht: Das Tier `
            + 'kann sie erst wieder benutzen, wenn es über ihre Taste neu angelernt ist. Hier bleibt es erhalten.')) {
        event.preventDefault();
        return;
    }
    const select = event.target.elements.access;
    if ((select?.value === 'Keep Out' || select?.value === 'Locked')
        && !confirm(`${accessDe(select.value)} für ${event.submitter.dataset.pet}: Das Tier könnte ausgesperrt werden. Fortfahren?`)) {
        event.preventDefault();
    }
});
document.getElementById('lock-controls').addEventListener('submit', event => {
    const mode = event.submitter?.value;
    if ((mode === 'Locked' || mode === 'Keep Out')
        && !confirm(`${lockDe(mode)}: Tiere, die draussen sind, kommen nicht mehr herein. Fortfahren?`)) {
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
    if (event.target.elements.use && !confirm('Die Klappe wird dieser Adresse antworten: Ist der andere Hub ausgesteckt?')) {
        event.preventDefault();
    }
});
document.getElementById('listen').addEventListener('submit', event => {
    if (listening && !confirm('Ist der andere Hub ausgesteckt? Dieser Hub antwortet der Klappe dann wieder.')) {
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
