// The menu, the look and the icons of the pages. Runs after lang.js.
const ICONS = {
    lock: '<rect x="4" y="11" width="16" height="10" rx="2"/><path d="M8 11V7a4 4 0 0 1 8 0v4"/>',
    unlock: '<rect x="4" y="11" width="16" height="10" rx="2"/><path d="M8 11V7a4 4 0 0 1 7.7-1.5"/>',
    battery: '<rect x="2" y="7" width="17" height="10" rx="2"/><path d="M22 11v2M6 10.5v3M10 10.5v3"/>',
    signal: '<path d="M4 20v-4M9.3 20v-8M14.7 20V8M20 20V4"/>',
    wifi: '<path d="M2.5 9.5a14 14 0 0 1 19 0M5.8 13a9 9 0 0 1 12.4 0M9 16.4a4.4 4.4 0 0 1 6 0M12 20h.01"/>',
    clock: '<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/>',
    moon: '<path d="M20 14.5A8.5 8.5 0 0 1 9.5 4a8.5 8.5 0 1 0 10.5 10.5z"/>',
    paw: '<circle cx="5" cy="11" r="1.7"/><circle cx="9.3" cy="6" r="1.7"/><circle cx="14.7" cy="6" r="1.7"/><circle cx="19" cy="11" r="1.7"/><path d="M12 11c-2.7 0-5.5 3.3-5.5 6 0 1.7 1.2 2.7 2.6 2.7 1.1 0 1.9-.5 2.9-.5s1.8.5 2.9.5c1.4 0 2.6-1 2.6-2.7 0-2.7-2.8-6-5.5-6z"/>',
    door: '<path d="M4 21h16M6 21V5a2 2 0 0 1 2-2h8a2 2 0 0 1 2 2v16M14 12h.01"/>',
    hub: '<rect x="3" y="14" width="18" height="7" rx="2"/><path d="M7 17.5h.01M12 14v-3M8.5 8a5 5 0 0 1 7 0M5.5 5a9 9 0 0 1 13 0"/>',
    tool: '<path d="M3 12h4l3-8 4 16 3-8h4"/>',
    settings: '<path d="M4 7h10M18 7h2M4 17h2M10 17h10"/><circle cx="16" cy="7" r="2"/><circle cx="8" cy="17" r="2"/>',
    menu: '<path d="M3 6h18M3 12h18M3 18h18"/>',
    close: '<path d="M18 6 6 18M6 6l12 12"/>',
    home: '<path d="M4 11l8-7 8 7v9H4zM10 20v-6h4v6"/>',
    tree: '<path d="M12 21v-9M12 16a6 6 0 0 1-5.6-8A5.6 5.6 0 0 1 12 3a5.6 5.6 0 0 1 5.6 5 6 6 0 0 1-5.6 8zM8 21h8"/>',
    both: '<path d="M4 8h14M14 4l4 4-4 4M20 16H6M10 12l-4 4 4 4"/>',
    globe: '<circle cx="12" cy="12" r="9"/><path d="M3 12h18M12 3a14 14 0 0 1 0 18a14 14 0 0 1 0-18Z"/>',
    info: '<circle cx="12" cy="12" r="9"/><path d="M12 11v5.5M12 7.5h.01"/>',
    down: '<path d="M12 3v11M8 10l4 4 4-4M4 20h16"/>',
    restart: '<path d="M20 12a8 8 0 1 1-2.3-5.6L20 8M20 3v5h-5"/>',
    key: '<circle cx="8" cy="15" r="4"/><path d="M11 12l9-9M16 7l3 3"/>'
};
document.body.insertAdjacentHTML('afterbegin', `<svg hidden>${Object.entries(ICONS)
    .map(([name, shapes]) => `<symbol id="i-${name}" viewBox="0 0 24 24">${shapes}</symbol>`).join('')}</svg>`);

const PROJECT = 'https://github.com/brunoz78/unsure-hub';
const LANGUAGES = {de: 'Deutsch', en: 'English'};    // one more takes its texts in lang.js and in L() of app.js

(() => {
    const top = document.querySelector('.topbar');
    if (!top) return;
    const setup = document.body.hasAttribute('data-setup');    // the access point: nothing else is there
    const onStatus = !!document.getElementById('view-start');
    const icon = name => `<svg class="icon" aria-hidden="true"><use href="#i-${name}"/></svg>`;
    const page = (href, name, text) => `<a href="${href}">${icon(name)}${text}</a>`;
    const looks = [['light', L('Hell', 'Light')], ['dark', L('Dunkel', 'Dark')], ['vivid', L('Bunt', 'Vivid')], ['', 'Auto']];

    top.insertAdjacentHTML('afterbegin', `<button type="button" class="round" id="menu-open" aria-controls="menu" aria-expanded="false" aria-label="${L('Menü öffnen', 'Open the menu')}">${icon('menu')}</button>`);
    document.body.insertAdjacentHTML('beforeend', `<div class="shade" id="shade"></div>
<nav class="menu" id="menu" aria-label="${L('Menü', 'Menu')}">
<div class="menu-head">Unsure Hub<button type="button" class="round" id="menu-close" aria-label="${L('Menü schliessen', 'Close the menu')}">${icon('close')}</button></div>
${setup ? '' : page('/#start', 'home', L('Übersicht', 'Overview')) + page('/#cats', 'paw', L('Katzen verwalten', 'Manage pets'))
        + page('/config', 'settings', L('Einstellungen', 'Settings')) + page('/#diagnostics', 'tool', L('Diagnose', 'Diagnostics'))
        + `<form method="POST" action="/restart" id="restart"><button type="submit" class="item">${icon('restart')}${L('Hub neu starten', 'Restart the hub')}</button></form>`
        + `<form method="POST" action="/logout"><button type="submit" class="item">${icon('lock')}${L('Abmelden', 'Sign out')}</button></form><hr>`}
<details><summary>${icon('globe')}${LANG === 'de' ? 'Sprache' : 'Language'}<span class="now">${LANGUAGES[LANG]}</span></summary>
${Object.entries(LANGUAGES).map(([code, name]) => `<button type="button" class="item sub" lang="${code}" data-lang="${code}" aria-pressed="${code === LANG}">${name}</button>`).join('')}</details>
<div class="looks" role="group" aria-label="${L('Darstellung', 'Look')}">${looks.map(([look, name]) => `<button type="button" data-look="${look}">${name}</button>`).join('')}</div>
${setup ? '' : `<hr><a href="${PROJECT}" target="_blank" rel="noopener">${icon('info')}<span>${L('Über', 'About')} <span id="menu-version"></span></span></a>`}
</nav>`);

    const menu = document.getElementById('menu'), opener = document.getElementById('menu-open');
    const open = on => {
        document.body.classList.toggle('open', on);
        opener.setAttribute('aria-expanded', on);
    };
    const close = () => {
        if (!document.body.classList.contains('open')) return;
        open(false);
        opener.focus();
    };
    opener.addEventListener('click', () => { open(true); document.getElementById('menu-close').focus(); });
    document.getElementById('menu-close').addEventListener('click', close);
    document.getElementById('shade').addEventListener('click', close);
    document.addEventListener('keydown', event => { if (event.key === 'Escape') close(); });

    // where the page is; the views of the status page are its anchors
    const mark = () => {
        const here = onStatus ? '/' + (document.getElementById(`view-${location.hash.slice(1)}`) ? location.hash : '#start') : location.pathname;
        menu.querySelectorAll('a').forEach(link => {
            if (link.getAttribute('href') === here) link.setAttribute('aria-current', 'page');
            else link.removeAttribute('aria-current');
        });
        open(false);
    };
    addEventListener('hashchange', mark);
    menu.addEventListener('click', event => { if (event.target.closest('a')) open(false); });
    mark();

    menu.querySelectorAll('[data-lang]').forEach(button => button.addEventListener('click', () => {
        if (button.dataset.lang === LANG) return;
        try { localStorage.setItem('lang', button.dataset.lang); } catch { return; }
        if (window.saveViewState) saveViewState();
        location.reload();
    }));

    // the look is applied in the head of each page, before anything is drawn
    const system = matchMedia('(prefers-color-scheme:dark)');
    let look = '';
    try { look = localStorage.getItem('look') ?? ''; } catch { /* no storage: the look of the system */ }
    const show = () => {
        document.documentElement.dataset.look = look || (system.matches ? 'dark' : 'light');
        menu.querySelectorAll('[data-look]').forEach(button => button.setAttribute('aria-pressed', button.dataset.look === look));
    };
    system.addEventListener('change', show);
    menu.querySelectorAll('[data-look]').forEach(button => button.addEventListener('click', () => {
        look = button.dataset.look;
        try { localStorage.setItem('look', look); } catch { /* for this page only */ }
        show();
    }));
    show();

    // the status page learns the version with its first status
    if (document.body.dataset.version) document.getElementById('menu-version')?.append(`(Version ${document.body.dataset.version})`);
    document.getElementById('restart')?.addEventListener('submit', event => {
        if (!confirm(L('Hub neu starten? Die Klappe behält so lange ihren Modus.', 'Restart the hub? The flap keeps its mode meanwhile.'))) event.preventDefault();
    });
})();
