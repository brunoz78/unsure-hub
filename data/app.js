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

const LOCK_DE = {Unlocked: 'Entsperrt', 'Keep In': 'Katzen eingesperrt', 'Keep Out': 'Katzen ausgesperrt', Locked: 'Beidseitig gesperrt',
    Curfew: 'Ausgangssperre', Unknown: 'unbekannt'};
const ACCESS_DE = {Unlocked: 'Frei', 'Indoor only': 'Nur Wohnung', 'Keep Out': 'Nur hinaus', Locked: 'Gesperrt'};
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
    // writing the curfew into a flap using records, and reading it back
    "reading the flap's memory...": 'liest den Speicher der Klappe …',
    'the flap has not answered yet, still trying...': 'die Klappe hat noch nicht geantwortet, versucht es weiter …',
    'no answer from the flap in ten minutes': 'in zehn Minuten keine Antwort der Klappe',
    'confirmed in the flap\'s memory': 'im Speicher der Klappe bestätigt',
    'acknowledged; the reading is too short to confirm it': 'bestätigt; die Rücklesung ist zu kurz, um es zu sichern',
    'acknowledged, but the flap\'s memory differs': 'bestätigt, aber der Speicher der Klappe weicht ab',
    'waiting for a session whose key covers all windows': 'wartet auf eine Sitzung, deren Schlüssel alle Fenster deckt',
    'queued: another command is in the way, retrying once it is done': 'eingereiht: ein anderer Befehl ist im Weg, neuer Versuch danach',
    'no curfew record found in this reading': 'kein Datensatz der Ausgangssperre in dieser Lesung gefunden',
    "the flap's curfew is not the one given, nothing written": 'die Ausgangssperre der Klappe ist nicht die angegebene, nichts geschrieben',
    'no session gave a key covering all windows in ten minutes': 'in zehn Minuten lieferte keine Sitzung einen Schlüssel für alle Fenster',
    // why they fail
    'the flap has a new session: capture its key in listening mode':
        'die Klappe hat eine neue Sitzung, deren Schlüssel noch fehlt (siehe Schlüsselsuche)',
    'no command key for the session of the flap': 'für die Sitzung der Klappe fehlt der Befehlsschlüssel',
    'no command key: capture it in listening mode': 'der Befehlsschlüssel fehlt noch (siehe Schlüsselsuche)',
    'the clock is not synchronised': 'die Uhr des Hubs ist nicht gestellt',
    'the key is searched again': 'der Schlüssel wird neu gesucht',
    'another command is waiting': 'ein anderer Befehl ist noch unterwegs',
    'the curfew is being written first': 'zuerst wird die Ausgangssperre geschrieben',
    'the curfew is being read first': 'zuerst wird die Ausgangssperre gelesen',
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
    'stopped without finding the key': 'beendet, ohne den Schlüssel zu finden'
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
    [/^reading the memory of the flap: place (\d+)$/, (m, place) => `liest den Speicher der Klappe: Platz ${place}`]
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
    return `${match[1] === 'A pet' ? 'Eine Katze' : match[1]} ${DIRECTION_DE[match[2]]}${match[3] ?? ''}`;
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
    const refuses = heard && !s.listening && s.refuses_commands;
    badge.className = 'badge ' + (refuses ? 'warn' : heard ? 'on' : 'off');
    setText('flap-link-text', refuses ? L('Klappe nimmt keine Befehle an', 'Flap takes no commands') : s.listening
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
    // a records flap confirms its clock through its own reports, not the register sync above
    if (clock.record_confirmed) return L('gestellt (gemäss Meldung der Klappe)', 'set (per the flap\u2019s reports)');
    if (clock.key_proven) return L('wird demnächst gestellt', 'to be set soon');
    // such a flap does not send the reports the key of its clock is learnt from
    if (records) return L('wird gestellt, wenn die Klappe neu startet', 'set when the flap restarts');
    return L('wartet auf genügend stündliche Meldungen der Uhr (bis zu 9 Stunden)', 'waiting for enough hourly clock reports (up to 9 hours)');
}

// key.ready already means key.session matches the flap's current one (flap_command_key_ready).
function commandKeyText(key, session) {
    if (!key) return L('keiner: Manche Klappen brauchen ihn, siehe Schlüsselsuche', 'none: some flaps need one, see Key search');
    if (!key.ready) {
        const now = session ? session.id : L('unbekannt', 'unknown');
        return L(`passt nicht: gehört zu Sitzung ${key.session}, die Klappe hat jetzt ${now} (siehe Schlüsselsuche)`, `does not fit: for session ${key.session}, the flap now has ${now} (see Key search)`);
    }
    return L('bereit', 'ready');
}

// Buttons telling where a pet is, when it did not use the flap.
function positionForm(pet) {
    const button = (name, label) => element('button', {type: 'submit', name, value: pet.slot,
        className: 'btn btn-light btn-small' + (pet.location === name ? ' active' : '')}, label);
    return element('form', {method: 'POST', action: '/location'},
        button('inside', L('Drinnen', 'Inside')), button('outside', L('Draussen', 'Outside')));
}


// How far a change of the lock mode or of an access has come, until the flap confirms it.
const CHANGE_STEPS = {
    waiting: L('wartet auf den vorigen Befehl …', 'waiting for the previous command …'),
    sending: L('wird gesetzt …', 'being set …'),
    received: L('von der Klappe empfangen, Bestätigung folgt', 'received by the flap, confirmation follows')
};

// Below the list of a pet: the change on its way, or why the latest one failed.
function changeNote(pet) {
    const note = element('div', {className: `change ${pet.change ? '' : 'failed'}`, role: 'status'});
    if (pet.change) {
        note.textContent = pet.change.to ? CHANGE_STEPS[pet.change.step]
            : L('Chip wird aus der Klappe entfernt …', 'removing the chip from the flap …');
    } else if (pet.change_failed) {
        note.textContent = L(`Nicht geändert: ${de(pet.change_failed)}`, `Not changed: ${pet.change_failed}`);
    } else {
        note.hidden = true;
    }
    return note;
}

// The switch keeping a pet in the home: it comes in but cannot go out. Shows what a flap using
// records lets the pet do, or what is being set: it can be changed again once that is confirmed or
// failed. The flap also knows "Keep Out" and "Locked" for a pet, which are only shown here.
function accessForm(pet, ready) {
    const known = pet.access !== null;
    const shown = pet.change?.to ?? pet.access;
    const indoor = shown === 'Indoor only', other = known && !indoor && shown !== 'Unlocked';
    const send = (value, attributes, ...children) => {
        const button = element('button', {type: 'submit', name: 'access', value, disabled: !known || !ready || !!pet.change, ...attributes}, ...children);
        button.dataset.pet = pet.name;
        return button;
    };
    const toggle = send(indoor ? 'Unlocked' : 'Indoor only', {className: 'switch', role: 'switch', ariaChecked: String(indoor),
        ariaLabel: L(`Nur Wohnung: ${pet.name}`, `Indoor only: ${pet.name}`)});
    const text = !known ? L('unbekannt', 'unknown') : indoor ? L('Kommt herein, aber nicht hinaus', 'Comes in but cannot go out')
        : other ? L(`Zurzeit: ${accessDe(shown)}`, `At present: ${shown}`) : L('Darf hinein und hinaus', 'May come in and go out');
    return element('form', {method: 'POST', action: '/command', className: 'indoor',
        title: known ? '' : L('Die Klappe hat nicht gemeldet, wo sie diesen Chip speichert', 'The flap has not told where it keeps this chip')},
        element('input', {type: 'hidden', name: 'pet', value: pet.slot}),
        element('div', {}, element('strong', {}, L('Nur Wohnung', 'Indoor only')), element('div', {className: 'muted'}, text)),
        ...(other ? [send('Unlocked', {className: 'btn btn-light btn-small'}, L('Freigeben', 'Let through'))] : []), toggle);
}

// Takes the chip of a pet out of the memory of the flap.
function removeForm(pet, ready) {
    const button = element('button', {type: 'submit', name: 'remove', value: pet.slot, disabled: pet.access === null || !ready || !!pet.change,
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
        element('input', {name: 'name', defaultValue: pet.name, maxLength: 31, ariaLabel: L('Name der Katze', 'Name of the pet'),
            required: true, pattern: '.*\\S.*', title: L('Name der Katze', 'Name of the pet')}),
        button);
}

// Takes a pet out of the hub: to the hub, a pet saved without a name is forgotten.
function deleteForm(pet, state) {
    const button = element('button', {type: 'submit', className: 'btn btn-light btn-small btn-danger',
        title: L('Name, Chip und Aufenthaltsort im Hub löschen', 'Delete its name, chip and position in the hub')}, L('Katze löschen', 'Delete pet'));
    Object.assign(button.dataset, {pet: pet.name, learned: state || ''});
    return element('form', {method: 'POST', action: '/pets'},
        element('input', {type: 'hidden', name: 'slot', value: pet.slot}), element('input', {type: 'hidden', name: 'name', value: ''}), button);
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

const label = text => element('div', {className: 'label'}, text);

const placeBadge = pet => element('span', {className: `place ${pet.location}`}, locationDe(pet.location));

// Where a pet is, as two buttons: the other one corrects it.
function placeSwitch(pet) {
    const button = (name, text) => element('button', {type: 'submit', name, value: pet.slot,
        className: `place ${pet.location === name ? name : ''}`, ariaPressed: String(pet.location === name)}, text);
    return element('form', {method: 'POST', action: '/location', className: 'places', role: 'group',
        ariaLabel: L(`Aufenthaltsort von ${pet.name}`, `Position of ${pet.name}`)},
        button('inside', L('drinnen', 'inside')), button('outside', L('draussen', 'outside')));
}

function petHead(pet, place) {
    return element('div', {className: 'pet-head'}, element('span', {}, pet.name), place);
}

function learnedBadge(state) {
    return element('div', {className: `learned ${state}`,
        title: state === 'no' ? L('Beim letzten Auslesen der Klappe nicht gefunden', 'Not found by the last reading of the flap') : ''}, LEARNED_TEXTS[state]);
}

// A pet in the overview: its position and, for a flap using records, its access.
function petCard(pet, s) {
    const key = s.command_key;
    const card = element('div', {className: 'pet'}, petHead(pet, placeSwitch(pet)));
    if (!key) return card;
    if (learned(pet, s) === 'no') card.append(learnedBadge('no'));
    else card.append(accessForm(pet, key.ready), changeNote(pet));
    return card;
}

// A pet where the pets are managed: its name, its position, and taking it out of the flap.
function petManageCard(pet, s) {
    const key = s.command_key;
    const card = element('section', {className: 'card pet-manage'}, petHead(pet, placeBadge(pet)));
    const state = key && learned(pet, s);
    if (key) card.append(learnedBadge(state));
    if (state === 'no') card.append(element('div', {className: 'muted teach'},
        L('Zum Anlernen die Taste «Haustier hinzufügen» an der Klappe einmal kurz drücken.', 'To teach the flap this pet, press its «add pet» button once, briefly.')));
    card.append(label('Name'), nameForm(pet));
    if (pet.chip) card.append(element('div', {className: 'muted chip'}, `Chip ${pet.chip}`));
    card.append(label(L('Aufenthaltsort korrigieren', 'Correct the position')), positionForm(pet));
    card.append(element('div', {className: 'pet-actions'}, ...(key ? [removeForm(pet, key.ready)] : []), deleteForm(pet, state)));
    if (key) card.append(changeNote(pet));
    return card;
}

const shownPets = {};

// Rebuilt only on a change, so that a button is not replaced while being pressed.
function fillPets(id, content, s, card) {
    const list = document.getElementById(id);
    if (content === shownPets[id] || list.contains(document.activeElement)) return;
    shownPets[id] = content;
    if (s.pets.length) list.replaceChildren(...s.pets.map(pet => card(pet, s)));
    else list.replaceChildren(element('div', {className: 'empty'}, L('Noch keine Katze: Sie erscheinen, sobald die Klappe sie meldet', 'No pet yet: they show up once the flap tells about them')));
}

function showPets(s) {
    const states = s.command_key ? s.pets.map(pet => learned(pet, s)) : [];
    const count = states.filter(state => state === 'yes').length;
    setText('pets-summary', !s.pets.length ? '' : L(`· ${s.pets.length} Katze${s.pets.length === 1 ? '' : 'n'}`, `· ${s.pets.length} pet${s.pets.length === 1 ? '' : 's'}`)
        + (states.every(state => state === 'yes' || state === 'no') && states.length ? L(`, ${count} angelernt`, `, ${count} learned`) : ''));
    const content = JSON.stringify([s.pets, s.command_key, states]);
    fillPets('pets', content, s, petCard);
    fillPets('pets-manage', content, s, petManageCard);
}

let shownTimes;     // the curfew times (register flap) last put in their fields
let curfewByHub = false;    // records flap: "Zeiten speichern" writes the windows onboard, not to registers

// The curfew. For a flap using records it is that of the hub, which changes the lock mode at the
// times of up to four windows. A flap keeping its own, in registers, has one window, written to it
// as soon as saved.
function showCurfew(s, ready) {
    const {offered, enabled, lock_at, unlock_at, more, flap} = s.curfew;
    document.getElementById('curfew-section').hidden = !offered;
    const byHub = !!s.command_key;
    curfewByHub = byHub;    // the submit handler below routes "Zeiten speichern" by flap type
    // a flap using records keeps its curfew in its own memory (the buttons below), so it gets no
    // hub-side on/off and no "hub only" warning; only a register flap's native curfew is marked
    setText('curfew-mark', byHub ? '' : L('Experimentell', 'Experimental'));
    // as the flap holds them; until they were read from it once, the times the hub knows. There, a
    // window with the same time twice is never in: shown as empty
    const windows = (byHub && s.curfew.windows)
        || [lock_at !== unlock_at ? {lock_at, unlock_at} : null, ...(byHub ? more : [])].map(w => w && {...w, on: true});
    const form = document.getElementById('curfew-controls');
    form.hidden = false;
    form.querySelectorAll('.window-on').forEach(cell => { cell.hidden = !byHub; });
    form.querySelectorAll('.switch').forEach(input => { input.disabled = !byHub; });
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
            form.elements[`on${i}`].checked = !!w?.on;
            form.elements[`on${i}`].dataset.empty = w ? '' : 'yes';
        });
        document.getElementById('curfew-unsaved').hidden = true;
    }
    // the hub-side on/off belongs only to a flap keeping its curfew in registers; a flap using
    // records has it onboard (the buttons below), so it shows no hub switch and no on/off state
    document.getElementById('curfew-hub-controls').hidden = byHub;
    if (byHub) {
        const on = windows.some(w => w?.on);
        setText('curfew-summary', L(`· ${on ? 'ein' : 'aus'}`, `· ${on ? 'on' : 'off'}`));
    } else {
        const button = document.getElementById('curfew-button');
        button.disabled = !ready && !enabled;
        button.value = enabled ? 'off' : 'on';
        button.formNoValidate = enabled;    // it can always be turned off
        button.textContent = enabled ? L('Ausgangssperre ausschalten und entriegeln', 'Disable curfew and unlock') : L('Ausgangssperre einschalten', 'Enable curfew');
        button.classList.toggle('active', enabled);
        setText('curfew-state', enabled ? L('ein', 'on') : L('aus', 'off'));
        setText('curfew-summary', L(`· ${enabled ? 'ein' : 'aus'}`, `· ${enabled ? 'on' : 'off'}`));
    }
    const note = document.getElementById('curfew-note');
    note.hidden = byHub;
    note.textContent = L(`Die Klappe führt ihre eigene Ausgangssperre: Speichern schreibt diese Zeiten hinein${
        flap ? ` (dort steht ${flap.lock_at} bis ${flap.unlock_at})` : ''}.`,
        `The flap keeps its own curfew: saving writes these times to it${
        flap ? ` (it has ${flap.lock_at} to ${flap.unlock_at})` : ''}.`);
    // A flap using records keeps the hub's curfew above only while the hub runs. Once the assigned
    // deep key reaches the windows (curfew_write.verified), they can be written into the flap's own
    // memory, where they hold even without the hub. The button rides the tested curfew_memory=write.
    const write = s.curfew_write;
    const canWrite = byHub && write && Array.isArray(write.verified) && write.verified.some(Boolean);
    document.getElementById('curfew-flap').hidden = !canWrite;
    if (canWrite) {
        setText('curfew-flap-note', L('Zwischen Sperrzeit und Entsperrzeit kommen die Katzen herein, aber nicht hinaus. «Speichern» schreibt die Fenster in die Klappe, sie gelten darum auch bei Ausfall von Hub, Strom oder Funk. «Aus der Klappe lesen» zeigt, was in der Klappe steht.',
            'Between the two times the pets come in but cannot go out. "Save" writes the windows into the flap, so they hold even if the hub, its power or the radio fails. "Read from the flap" shows what the flap holds.'));
        document.getElementById('curfew-flap-read').textContent = L('Aus der Klappe lesen', 'Read from the flap');
        const status = de(write.status) || de(s.curfew_read_status) || '';
        setText('curfew-flap-status', status);
        // what "Aus der Klappe lesen" last found the flap holding, so the read has a visible result
        const memory = document.getElementById('curfew-flap-memory');
        const mem = s.curfew_memory;
        if (Array.isArray(mem)) {
            const hhmm = t => t ? `${String(t.hour).padStart(2, '0')}:${String(t.minute).padStart(2, '0')}` : '??:??';
            const on = mem.filter(w => w.on && w.reach >= 9).map(w => `${hhmm(w.start)}–${hhmm(w.end)}`);
            const partial = mem.some(w => w.reach < 9);
            memory.textContent = L('In der Klappe: ', 'In the flap: ')
                + (on.length ? `${on.join(' · ')} ${L('(ein)', '(on)')}` : L('keine Sperre aktiv', 'no curfew on'))
                + (partial ? L(' — teils nicht lesbar', ' — partly unreadable') : '');
        } else {
            memory.textContent = '';
        }
    }
}

// Reads the four windows of the curfew table into the wsN/weN/woN fields the flap's own curfew
// memory takes (curfew_entries_of_form in web_ui.c), then posts curfew_memory=write or =read to
// /command -- same origin, so the password already entered in the browser is reused.
async function writeCurfewToFlap(action) {
    const form = document.getElementById('curfew-controls');
    const body = new URLSearchParams({curfew_memory: action});
    if (action === 'write') {
        const rows = [['lock_at', 'unlock_at'], ['w1l', 'w1u'], ['w2l', 'w2u'], ['w3l', 'w3u']];
        let any = false, wrong = 0;
        rows.forEach(([lock, unlock], i) => {
            const from = form.elements[lock].value, to = form.elements[unlock].value;
            const on = form.elements[`on${i}`].checked, whole = from && to;
            if (on && (!whole || from === to)) wrong ||= i + 1;
            // one which is off keeps its times in the flap
            body.set(`ws${i}`, whole ? from : '');
            body.set(`we${i}`, whole ? to : '');
            if (on) { body.set(`wo${i}`, 'on'); any = true; }
        });
        if (wrong) {
            alert(L(`Fenster ${wrong} ist eingeschaltet und braucht zwei verschiedene Zeiten.`, `Window ${wrong} is on and takes two different times.`));
            return;
        }
        if (!any && !confirm(L('Alle Fenster sind aus: Die Ausgangssperre gilt dann nicht mehr. Fortfahren?', 'All windows are off: the curfew then no longer applies. Continue?'))) return;
    }
    const status = document.getElementById('curfew-flap-status');
    status.textContent = L('sendet…', 'sending…');
    try {
        const response = await request('/command', {method: 'POST', body});
        if (!response.ok) status.textContent = `${L('Fehler', 'error')} ${response.status}`;
        else {
            if (action === 'write') document.getElementById('curfew-unsaved').hidden = true;
            else shownTimes = undefined;    // what the flap holds replaces what was typed
            refreshStatus();
        }
    } catch {
        status.textContent = L('Fehler beim Senden', 'could not send');
    }
}
document.getElementById('curfew-flap-read').addEventListener('click', () => writeCurfewToFlap('read'));

document.getElementById('curfew-controls').addEventListener('submit', event => {
    // a records flap keeps its curfew onboard: "Zeiten speichern" writes it there, not to registers
    if (curfewByHub) {
        event.preventDefault();
        writeCurfewToFlap('write');
        return;
    }
    const inputs = [...event.target.querySelectorAll('#curfew-table input[type=time]:enabled')];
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

document.getElementById('curfew-table').addEventListener('input', event => {
    if (!curfewByHub) return;
    const [from, to, on] = event.target.closest('tr').querySelectorAll('input');
    // times given to a window which had none are meant to apply
    if (event.target !== on && on.dataset.empty && from.value && to.value) {
        on.checked = true;
        on.dataset.empty = '';
    }
    document.getElementById('curfew-unsaved').hidden = false;
});

// What each mode does, and the look of its icon.
const LOCK_LOOK = {
    Unlocked: ['open', L('Angelernte Katzen kommen hinein und hinaus', 'Known pets come in and go out')],
    'Keep In': ['part', L('Katzen kommen herein, aber nicht hinaus', 'Pets come in but cannot go out')],
    'Keep Out': ['part', L('Katzen kommen hinaus, aber nicht herein', 'Pets go out but cannot come in')],
    Locked: ['shut', L('Keine Katze kommt hindurch', 'No pet can pass')]
};

// The lock mode, and the buttons changing it.
function showLock(s, ready) {
    // during the curfew of the hub, the mode the flap is in too
    const change = s.lock_change;
    setText('lock-mode', change ? lockDe(change.to) : s.lock_mode === s.flap_mode ? lockDe(s.lock_mode)
        : `${lockDe(s.lock_mode)} (${lockDe(s.flap_mode)})`);
    const [look, help] = LOCK_LOOK[s.flap_mode] ?? ['', ''];
    const icon = document.getElementById('lock-icon');
    icon.className = `state-icon ${change ? '' : look}`;     // not yet that of the flap
    icon.querySelector('use').setAttribute('href', look === 'open' ? '#i-unlock' : '#i-lock');
    setText('lock-help', change ? L(`${CHANGE_STEPS[change.step]} (bisher ${lockDe(s.flap_mode)})`, `${CHANGE_STEPS[change.step]} (so far ${s.flap_mode})`) : help);
    const failed = document.getElementById('lock-failed');
    failed.hidden = !!change || !s.lock_failed;
    failed.textContent = failed.hidden ? '' : L(`Nicht geändert: ${de(s.lock_failed)}`, `Not changed: ${s.lock_failed}`);
    document.querySelectorAll('#lock-controls button').forEach(button => {
        const current = button.value === (change ? change.to : s.lock_mode);
        button.disabled = !ready || !!change;
        button.classList.toggle('active', current);
        button.setAttribute('aria-pressed', current);
    });
}

function showBattery(battery) {
    setText('battery', battery ? `${battery.pct} %` : L('wartet', 'waiting'));
    if (battery) document.getElementById('battery').append(element('small', {}, `${battery.volts.toFixed(2)} V`));
    const meter = document.getElementById('battery-meter');
    meter.hidden = !battery;
    meter.classList.toggle('low', !!battery && battery.pct <= 25);
    meter.firstElementChild.style.width = `${battery?.pct ?? 0}%`;
}

// A signal in dBm, the closer to 0 the better: very good, good and weak from the given levels on.
function showLevel(id, dbm, [best, good, weak], none, more = '') {
    const known = typeof dbm === 'number';
    const quality = dbm >= best ? L('sehr gut', 'very good') : dbm >= good ? L('gut', 'good') : dbm >= weak ? L('knapp', 'weak') : L('unzuverlässig', 'unreliable');
    setText(id, known ? `${dbm} dBm` : none);
    if (known) document.getElementById(id).append(element('small', {}, quality + more));
    const meter = document.getElementById(`${id}-meter`);
    meter.hidden = !known;
    meter.classList.toggle('low', known && dbm < good);
    meter.firstElementChild.style.width = `${known ? Math.max(4, Math.min(100, (dbm + 95) * 2)) : 0}%`;
}

// How strongly the hub receives the flap, and its Wi-Fi, which needs a stronger signal.
function showSignal(dbm) {
    showLevel('signal', dbm, [-65, -75, -85], L('keine Verbindung', 'no connection'));
}

function showWifi(wifi) {
    showLevel('wifi', wifi?.signal, [-60, -70, -80], L('wird gemessen', 'measuring'),
        L(` · Kanal ${wifi?.channel}`, ` · channel ${wifi?.channel}`));
}

// The session of the flap, and the state of its register key where one is expected.
function sessionText(session, records) {
    if (!session) return L('wartet auf die Klappe', 'waiting for the flap');
    const state = session.verified ? L('Schlüssel geprüft', 'key verified') : records ? '' : L('Schlüssel noch nicht geprüft', 'key not verified yet');
    return `${session.id}${state ? ' - ' + state : ''}`;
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
    document.getElementById('key-card').hidden = !s.command_key;
    document.getElementById('assign-key-button').disabled = !!s.key_assign_busy;
    const assign = document.getElementById('key-assign-state');
    assign.hidden = !s.key_assign;
    assign.textContent = s.key_assign ? de(s.key_assign) ?? s.key_assign : '';
    document.getElementById('time-controls').hidden = !s.command_key;
    document.getElementById('time-button').disabled = !s.command_key?.ready;
    document.getElementById('time-offset').disabled = !s.command_key?.ready;
    setText('time-state', de(s.time_set) ?? L('sendet, was auch der andere Hub sendet: UTC, ohne Zeitzone', 'sends what the other hub sends too: UTC, without a time zone'));
    const clock = s.record_clock;
    document.getElementById('clock-state').hidden = !clock;
    if (clock) {
        // a report reaches the hub a few seconds after the flap writes it: the flap then seems behind
        const late = -clock.offset_s;
        setText('clock-state', L(`Letzte Meldung: ${clock.utc} UTC, `, `Latest report: ${clock.utc} UTC, `)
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
        element('input', {name: 'name', placeholder: L('Name der Katze', 'Name of the pet'), required: true, maxLength: 31}),
        element('button', {type: 'submit', className: 'btn btn-light btn-small'}, L('Diese Katze hinzufügen', 'Add this pet')));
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
    // the second event of a report has always been one without a chip so far: until the hub can
    // tell for sure, it has no chip number, and calling it an unknown chip would be misleading
    const second = passage.record > 1 && !passage.pet && !passage.chip_number;
    const who = passage.pet ?? (second ? L('Zweites Ereignis', 'Second event') : L('Unbekannter Chip', 'Unknown chip'));
    const record = passage.record > 1 ? `, Record ${passage.record}` : '';
    const direction = directionDe(passage.direction) ??
        (second ? L('vermutlich ohne Chip', 'probably without a chip') : L('Richtung unbekannt', 'direction unknown'));
    const chip = passage.chip_number ? `Chip ${passage.chip_number}` : L('Chipnummer noch nicht lesbar', 'chip number not readable yet');
    const row = element('div', {className: 'passage'},
        element('p', {}, element('time', {}, passage.time ?? '--:--:--'), element('strong', {}, who), direction),
        element('div', {className: 'muted code'}, chip + record));
    // the direction bytes of other records mean nothing: only those of a pet calibrate them
    if (passage.slot && !passage.direction) {
        const option = (value, label) => element('option', {value}, label);
        row.append(element('form', {method: 'POST', action: '/passage'},
            element('input', {type: 'hidden', name: 'id', value: passage.id}),
            element('select', {name: 'action', required: true, ariaLabel: L('Was die Katze getan hat', 'What the pet did')},
                element('option', {value: '', selected: true, disabled: true}, L('Was hat sie getan?', 'What did it do?')),
                option('out', L('Sie ging hinaus', 'It went out')), option('in', L('Sie kam herein', 'It came in')),
                option('not-out', L('Sie ging nicht hinaus', 'It did not go out')), option('not-in', L('Sie kam nicht herein', 'It did not come in'))),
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
    setText('hub-address-note', s.hub_address_default ? L('aus der MAC dieses Chips gebildet', 'built from the MAC of this chip') : L('von einem anderen Hub übernommen', 'taken from another hub'));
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
    // one block each, as a table of them is wider than its card; the log of one hub is chosen below
    list.replaceChildren(...s.heard.map(p => {
        const mine = p.address === s.hub_address;
        const block = element('div', {className: 'heard'},
            element('div', {className: 'heard-head'},
                element('strong', {}, roleDe(p.role) + (mine ? L(' (dieser Hub)', ' (this hub)') : '')),
                element('small', {className: 'muted'}, L(`${p.frames} Pakete · ${new Date(p.last * 1000).toLocaleTimeString()}`,
                    `${p.frames} frames · ${new Date(p.last * 1000).toLocaleTimeString()}`))),
            element('code', {}, p.address));
        if (p.role === 'hub' && !mine) block.append(listenButton('use', p.address, L('Diese Adresse verwenden', 'Use this address'),
            L('Diese Adresse übernehmen, um seine Klappe ohne neues Koppeln zu übernehmen', 'Take this address, to take its flap over without pairing it')));
        return block;
    }));
}

function showListening(s) {
    const on = s.listening;
    const button = document.getElementById('listen-button');
    setText('listen-state', on ? L('hört mit, der Klappe wird nichts gesendet', 'listening, nothing is sent to the flap') : L('aus, dieser Hub antwortet der Klappe', 'off, this hub answers the flap'));
    document.getElementById('listen-hint').hidden = !on;
    button.value = on ? 'off' : 'on';
    button.textContent = on ? L('Mithören beenden', 'Stop listening') : L('Mithören starten', 'Start listening');
    button.disabled = false;
    listening = on;
    showHeard(s);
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
    setText('command-key', commandKeyText(s.command_key, s.session));
    setText('key-search', de(s.key_search) || '-');
    setText('command-status', de(s.command_status));
    showBattery(s.battery);
    showSignal(s.signal);
    showWifi(s.wifi);
    const version = document.getElementById('menu-version');
    if (version) version.textContent = `(Version ${s.firmware})`;
    document.getElementById('chips-hint').hidden = !s.new_chips.length;
    const [event, at] = (eventDe(s.last_event) ?? '-').split(' · ');
    setText('last-event', event);
    if (at) document.getElementById('last-event').append(element('small', {}, at));
    showPets(s);
    showControls(s);
    // a command is confirmed within seconds
    clearTimeout(soon);
    if (s.lock_change || s.pets.some(pet => pet.change) || /^(sending|another command)/.test(s.command_status)) soon = setTimeout(refreshStatus, 3000);
    showChips('new-chips', s.new_chips, L('Neuer Chip', 'New chip'));
    showPassages(s);
}

// A sign-in that ended leads to the sign-in page, which comes back to this view.
async function request(url, options) {
    const response = await fetch(url, options);
    if (response.status === 401) {
        location.href = '/login' + location.hash;
        throw new Error('401');
    }
    return response;
}

async function refreshStatus() {
    try {
        const response = await request('/api/status', {cache: 'no-store'});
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

// The enciphered part of a frame gives the key of the flap where its content is known, which the
// log often tells in the line beside: only its type, number and session are left.
function shortFrame(text) {
    return text.replace(/^(\S+ 01[0-9a-f]{6})([0-9a-f]{16,})$/, (_, head, rest) => `${head}… (${4 + rest.length / 2} bytes)`);
}

function saveLog(whole) {
    const lines = whole ? keptLines() : Array.from(kept.values(), line => logLine({...line, text: shortFrame(line.text)}));
    const file = new Blob([lines.join('\n') + '\n'], {type: 'text/plain'});
    const link = element('a', {href: URL.createObjectURL(file), download: whole ? 'unsure-hub-log-private.txt' : 'unsure-hub-log.txt'});
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 10000);    // after the download started
}

const diagnostics = document.getElementById('view-diagnostics');
const logSection = document.getElementById('log-section');
const rawdumpSection = document.getElementById('rawdump-section');
let clearings = 0;    // a log requested before the latest clearing is out of date
let dumpClearings = 0;    // the same for the dump, whose request takes a while: it is streamed

function showLog() {
    setPane('log', keptLines().join('\n') || L('Noch nichts', 'Nothing yet'));
}

// Only fetched while actually shown: another view, or folding the section, stops the traffic.
const logRoutineField = document.getElementById('log-routine');

async function refreshLog() {
    if (diagnostics.hidden || !logSection.open) return;
    const asked = clearings;
    try {
        const response = await request('/api/log', {cache: 'no-store'});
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
        const response = await request('/log/filter', {method: 'POST',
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

// Only fetched while actually shown, as the log.
const routineField = document.getElementById('rawdump-routine');

async function refreshRawdump() {
    if (diagnostics.hidden || !rawdumpSection.open) return;
    const asked = dumpClearings;
    try {
        const response = await request('/api/rawdump', {cache: 'no-store'});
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
        const response = await request('/rawdump/filter', {method: 'POST',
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
        const response = await request('/rawdump/clear', {method: 'POST'});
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
        const response = await request('/log/clear', {method: 'POST'});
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

logSection.addEventListener('toggle', refreshLog);
rawdumpSection.addEventListener('toggle', refreshRawdump);
document.getElementById('save-log').addEventListener('click', () => saveLog(false));
document.getElementById('save-log-whole').addEventListener('click', () => saveLog(true));
document.getElementById('save-rawdump').addEventListener('click', saveRawdump);
document.getElementById('clear-rawdump').addEventListener('click', clearRawdump);
document.getElementById('filter-rawdump').addEventListener('click', filterRawdump);
routineField.addEventListener('keydown', event => {
    if (event.key === 'Enter') filterRawdump();
});
for (const id of ['pets', 'pets-manage']) document.getElementById(id).addEventListener('submit', event => {
    const name = event.target.elements.namedItem('name');
    if (name && !name.value.trim()) {
        const {pet, learned: state} = event.submitter.dataset;
        const back = state === 'yes' ? L('\n\nIhr Chip ist noch in der Klappe angelernt: Entferne sie zuerst aus der Klappe, sonst kommt sie beim nächsten Lesen als neue Katze zurück.',
            '\n\nIts chip is still learned by the flap: remove it from the flap first, or the next reading adds it back as a new pet.')
            : state === 'no' ? '' : L('\n\nSteht ihr Chip noch in der Klappe, kommt sie beim nächsten Lesen als neue Katze zurück.',
                '\n\nIf its chip is still in the flap, the next reading adds it back as a new pet.');
        if (!confirm(L(`${pet} im Hub löschen, mit Name, Chip und Aufenthaltsort?`, `Delete ${pet} in the hub: its name, chip and position?`) + back)) {
            event.preventDefault();
        }
        return;
    }
    if (event.submitter?.name === 'remove'
        && !confirm(L(`${event.submitter.dataset.pet} aus der Klappe entfernen? Der Chip wird aus ihrem Speicher gelöscht: Die Katze `
            + 'kann die Klappe erst wieder benutzen, wenn sie über deren Taste neu angelernt ist. Hier bleibt sie erhalten.',
            `Remove ${event.submitter.dataset.pet} from the flap? Its chip is deleted from the memory of the flap: the pet `
            + 'can only use it again once added with the button of the flap. It is kept here.'))) {
        event.preventDefault();
        return;
    }
});
document.getElementById('lock-controls').addEventListener('submit', event => {
    const mode = event.submitter?.value;
    const effect = {
        'Keep In': L('Keine Katze kommt mehr hinaus.', 'No pet will be able to go out.'),
        'Keep Out': L('Keine Katze kommt mehr herein.', 'No pet will be able to come in.'),
        Locked: L('Keine Katze kommt mehr hinaus oder herein.', 'No pet will be able to go out or come in.')
    }[mode];
    if (effect && !confirm(`${lockDe(mode)}: ${effect} ${L('Fortfahren?', 'Continue?')}`)) event.preventDefault();
});
document.getElementById('key-controls').addEventListener('submit', event => {
    if (!confirm(L('Schlüssel neu suchen? Der Hub vergisst den jetzigen und vergibt der Klappe einen neuen. Bewege danach das Türchen ein paarmal. '
        + 'Bis es geklappt hat, kann er ihr nichts senden: meist eine Minute, selten bis zu 45 Minuten. Sie bleibt so lange verriegelt oder offen wie jetzt.',
        'Search the key again? The hub forgets the present one and assigns a new one to the flap. Then move the door a few times. '
        + 'Until this has worked it cannot send anything to the flap: mostly a minute, rarely up to 45 minutes. It stays locked or open as it is now.'))) {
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
// The views of the page, by the anchor in its address.
const VIEWS = {start: L('Übersicht', 'Overview'), cats: L('Katzen verwalten', 'Manage pets'), diagnostics: L('Diagnose', 'Diagnostics')};

function currentView() {
    const name = location.hash.slice(1);
    return Object.hasOwn(VIEWS, name) ? name : 'start';
}

function showView() {
    const view = currentView();
    for (const name of Object.keys(VIEWS)) document.getElementById(`view-${name}`).hidden = name !== view;
    setText('title', VIEWS[view]);
    window.scrollTo(0, 0);
    refreshLog();
    refreshRawdump();
}

// Every button here is a plain form submit, after which the hub sends the browser back to "/":
// remembers the view, the scroll position and which <details> sections were open across that.
function saveViewState() {
    sessionStorage.setItem('back', JSON.stringify([currentView(), window.scrollY]));
    const open = [...document.querySelectorAll('details[id]')].filter(d => d.open).map(d => d.id);
    localStorage.setItem('openSections', JSON.stringify(open));
}

function restoreViewState() {
    let open, back;
    try { open = JSON.parse(localStorage.getItem('openSections')); } catch { open = null; }
    if (open) document.querySelectorAll('details[id]').forEach(d => { d.open = open.includes(d.id); });
    try { back = JSON.parse(sessionStorage.getItem('back')); } catch { back = null; }
    sessionStorage.removeItem('back');
    if (back && !location.hash && back[0] !== 'start') location.replace(`#${back[0]}`);    // marked in the menu too
    showView();
    // the pets and passages come with the first status: only then is the page as long as before
    return () => {
        if (!back) return;
        if (back[0] === currentView()) window.scrollTo(0, back[1]);
        setTimeout(refreshStatus, 1000);    // the hub may have answered before taking up what was sent
    };
}
document.addEventListener('submit', event => { if (!event.defaultPrevented) saveViewState(); });
const scrollBack = restoreViewState();
addEventListener('hashchange', showView);

refreshStatus().then(scrollBack);
setInterval(refreshStatus, 10000);
setInterval(refreshLog, 3000);
setInterval(refreshRawdump, 3000);
