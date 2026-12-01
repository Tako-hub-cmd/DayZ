// Einstieg der Oberfläche: Kopfleiste oben, verschiebbares Tab-Fenster in der Mitte, Verbindung zum Host.
import { createBridge } from './bridge.js';
import { accentControl, button, chipsControl, closePopover, colorControl, dropdownControl, isCapturing, keyControl, keyLabel, keyName, masterControl, numberControl, popoverOpen,
    segmentsControl, sliderControl, textControl, toggleControl } from './controls.js';
import { clamp, h } from './dom.js';
import { missingStrings, setLanguage, t } from './i18n.js';
import { flag, icon, logo } from './icons.js';
import { createItemList, itemStats, items, loadItems } from './itemlist.js';
import { clearProfile, getStoredProfile, loginWithDiscord, storeProfile } from './auth.js';
import { createMock } from './mock.js';
import { CONFIG_SEARCH, TABS } from './options.js';
import { createParticles } from './particles.js';
import { createPreview } from './preview.js';
import { Store } from './store.js';
import { applyTheme } from './theme.js';

const store = new Store();
const overlay = document.getElementById('overlay'), topbar = document.getElementById('topbar'), win = document.getElementById('win');
const particles = createParticles(document.getElementById('embers'));
const app = {
    tab: 'players', group: {}, slots: [], activeSlot: '', selectedSlot: '', user: null, stats: [], visible: true, position: null,
    system: { adapter: '', frameMs: 0, version: '', maps: [], model: '' },
    live: [], topLive: [], preview: null, modal: null,
};

const ctx = {
    get: (row) => store.get(row.store ?? 'profile', row.path),
    set: (row, value) => store.set(row.store ?? 'profile', row.path, value),
    source: (name) => (name === 'maps' ? app.system.maps : name === 'lootCounts' ? itemStats(store.view('profile').loot).perCategory : []),
    sparks(el) {
        const r = el.getBoundingClientRect();
        particles.burst(r.right - 10, r.top + r.height / 2, 6);
    },
};

const previewDeps = {
    profile: () => store.view('profile'),
    motion: () => !store.get('prefs', 'reduceMotion'),
    visible: () => app.visible && !app.loginRender,
    tab: () => app.tab,
    slot: () => app.slots.find((s) => s.name === app.selectedSlot) ?? app.slots.find((s) => s.name === app.activeSlot) ?? null,
    activeSlot: () => app.activeSlot,
    redraw: () => app.preview?.update(),
};

const itemDeps = {
    loot: () => store.view('profile').loot,
    language: () => (store.get('prefs', 'language') === 1 ? 'en' : 'de'),
    pick: (list) => store.set('profile', 'loot.items', list),
    warn: (text) => toast(text, 'warn'),
};

// ---------------------------------------------------------------- Kopfleiste

// Die Tab-Markierung hängt an den Maßen der Tabs: sobald sich die Leiste ändert (Schrift geladen, Sprache,
// Fensterbreite), neu setzen.
const tabsObserver = new ResizeObserver(() => markTab());

function renderTopbar() {
    app.topLive = [];
    const distance = sliderControl(ctx, { label: 'Distance', path: 'distance', min: 50, max: 1200, step: 10, unit: 'm', decimals: 0 });
    app.topLive.push(() => distance.update(false));

    const results = h('div', { class: 'search-results', role: 'listbox', hidden: true });
    const search = h('input', { id: 'search', type: 'search', placeholder: t('SearchSettings'), 'aria-label': t('SearchSettings'), autocomplete: 'off', spellcheck: 'false' });
    let found = [], active = 0;
    const show = () => {
        const query = search.value.trim().toLowerCase();
        found = query ? searchEntries().filter((entry) => entry.text.toLowerCase().includes(query)).slice(0, 8) : [];
        active = 0;
        results.hidden = !query;
        results.replaceChildren(...(found.length
            ? found.map((entry, i) => h('div', { class: 'option' + (i === 0 ? ' is-active' : ''), role: 'option', onpointerdown: (event) => (event.preventDefault(), jump(entry)) },
                h('span', {}, entry.text), h('span', { class: 'option-where' }, `${t(entry.tab.name)} › ${t(entry.group)}`)))
            : [h('div', { class: 'option is-empty' }, t('NoMatches'))]));
    };
    const jump = (entry) => {
        search.value = '';
        show();
        search.blur();
        selectTab(entry.tab.id);
        const row = win.querySelector(`[data-row="${entry.key}"]`);
        if (!row) return;
        row.classList.add('is-marked');
        row.scrollIntoView({ block: 'center' });
        setTimeout(() => row.classList.remove('is-marked'), 2400);
    };
    search.addEventListener('input', show);
    search.addEventListener('blur', () => (results.hidden = true));
    search.addEventListener('focus', show);
    search.addEventListener('keydown', (event) => {
        if (event.key === 'ArrowDown' || event.key === 'ArrowUp') {
            event.preventDefault();
            if (found.length === 0) return;
            active = (active + (event.key === 'ArrowDown' ? 1 : found.length - 1)) % found.length;
            [...results.children].forEach((option, i) => option.classList.toggle('is-active', i === active));
        } else if (event.key === 'Enter' && found[active]) {
            jump(found[active]);
        } else if (event.key === 'Escape') {
            event.stopPropagation();
            search.value = '';
            show();
            search.blur();
        }
    });

    const user = app.user ?? { name: '', initials: '··', role: 'RoleUser' };

    topbar.replaceChildren(
        h('div', { class: 'brand' }, h('span', { class: 'logo', html: logo(30) }),
            h('div', { class: 'brand-text' }, h('span', { class: 'brand-name' }, 'NEXUS'), h('span', { class: 'brand-sub' }, `Overlay · v${app.system.version}`))),
        h('nav', { id: 'tabs', role: 'tablist', 'aria-label': 'Tabs', onkeydown: tabKeys }, h('span', { class: 'tab-indicator' }),
            TABS.map((tab) => h('button', { class: 'tab', type: 'button', role: 'tab', dataset: { tab: tab.id }, 'aria-selected': 'false', title: t(tab.name), onclick: () => selectTab(tab.id) },
                h('span', { class: 'tab-icon', html: icon(tab.id, 20) }), h('span', { class: 'tab-label' }, t(tab.name))))),
        h('div', { class: 'top-distance', dataset: { row: 'distance' }, title: t('DistanceTip') }, h('span', { class: 'top-label' }, t('Distance')), distance.el),
        h('label', { class: 'search-box' }, h('span', { class: 'search-icon', html: icon('search', 16) }), search, h('kbd', {}, t('SearchShortcut')), results),
        h('div', { class: 'lang-switch', role: 'radiogroup', 'aria-label': t('Language') }, langButtons(store.get('prefs', 'language'), (value) => store.set('prefs', 'language', value), '#topbar .lang-switch')),
        renderAvatar(user));
    tabsObserver.disconnect();
    for (const tab of topbar.querySelectorAll('.tab')) tabsObserver.observe(tab);
}

// Prefs::language: 1 Englisch, 0 Deutsch. Eine Auswahlgruppe ist ein Tab-Stopp; Pfeiltasten wechseln die Sprache.
// Der Wechsel zeichnet die Gruppe neu, danach steht der Fokus wieder auf der gewählten Flagge.
const LANGS = [[1, 'us', 'English'], [0, 'de', 'Deutsch']];
function langButtons(current, pick, group) {
    const choose = (value, hadFocus) => {
        pick(value);
        if (hadFocus) document.querySelector(`${group} [aria-checked="true"]`)?.focus();
    };
    return LANGS.map(([value, code, name], i) =>
        h('button', { type: 'button', class: 'lang-btn' + (current === value ? ' is-active' : ''), role: 'radio', 'aria-checked': String(current === value), title: name, 'aria-label': name,
            tabIndex: current === value ? 0 : -1, html: flag(code),
            onclick: (event) => choose(value, event.currentTarget === document.activeElement),
            onkeydown: (event) => {
                const step = { ArrowRight: 1, ArrowDown: 1, ArrowLeft: -1, ArrowUp: -1 }[event.key];
                if (!step) return;
                event.preventDefault();
                event.stopPropagation();
                choose(LANGS[(i + step + LANGS.length) % LANGS.length][0], true);
            } }));
}

function renderAvatar(user) {
    const discord = getStoredProfile();
    const name = discord?.displayName ?? user.name;
    const initials = discord ? initialsOf(discord.displayName || discord.username) : user.initials;
    const role = discord ? '' : t(user.role);

    const avatarEl = discord?.avatarUrl
        ? h('img', { class: 'avatar-img', src: discord.avatarUrl, alt: name, width: 32, height: 32 })
        : h('span', { class: 'avatar-initials' }, initials);

    return h('div', {
        class: 'avatar',
        title: name,
        tabIndex: 0,
        role: 'button',
        onclick: () => showAvatarMenu(),
        onkeydown: (e) => { if (e.key === 'Enter' || e.key === ' ') showAvatarMenu(); },
    }, avatarEl, role ? h('span', { class: 'avatar-role' }, role) : null);
}

// Bis zu zwei Anfangsbuchstaben: "Tako Hub" → "TH", "tako" → "TA".
function initialsOf(name) {
    const words = String(name || '?').trim().split(/\s+/).filter(Boolean);
    return (words.length > 1 ? words[0][0] + words[1][0] : (words[0] || '?').slice(0, 2)).toUpperCase();
}

function showAvatarMenu() {
    const discord = getStoredProfile();
    if (!discord) return;
    modal({
        title: discord.displayName || discord.username,
        text: `@${discord.username}`,
        confirm: t('SignOut'),
        danger: true,
    }).then((ok) => {
        if (!ok) return;
        clearProfile();
        if (bridge.hosted) bridge.send({ type: 'logout' });
        showLoginGate();
    });
}

function tabKeys(event) {
    const step = event.key === 'ArrowRight' ? 1 : event.key === 'ArrowLeft' ? -1 : 0;
    if (!step) return;
    event.preventDefault();
    stepTab(step);
    topbar.querySelector('.tab[aria-selected="true"]').focus();
}

function markTab() {
    const indicator = topbar.querySelector('.tab-indicator');
    for (const tab of topbar.querySelectorAll('.tab')) {
        const selected = tab.dataset.tab === app.tab;
        tab.setAttribute('aria-selected', String(selected));
        tab.tabIndex = selected ? 0 : -1;
        if (selected && indicator) {
            indicator.style.setProperty('--x', `${tab.offsetLeft}px`);
            indicator.style.setProperty('--w', `${tab.offsetWidth}px`);
        }
    }
}

function selectTab(id) {
    if (app.tab === id) return;
    app.tab = id;
    closePopover();
    renderWindow();
}

function stepTab(step) {
    const index = TABS.findIndex((tab) => tab.id === app.tab);
    selectTab(TABS[(index + step + TABS.length) % TABS.length].id);
}

function searchEntries() {
    const entries = [], seen = new Set();
    for (const tab of TABS) {
        for (const card of tab.cards) {
            for (const row of card.rows) {
                const id = `${tab.id}/${row.label}`;
                if (seen.has(id)) continue;
                seen.add(id);
                entries.push({ tab, group: card.group, text: t(row.label), key: row.path });
            }
        }
    }
    const config = TABS.find((tab) => tab.id === 'config');
    for (const entry of CONFIG_SEARCH) entries.push({ tab: config, group: entry.group, text: t(entry.label), key: entry.label });
    return entries;
}

// ---------------------------------------------------------------- Fenster

const CONTROLS = { toggle: toggleControl, slider: sliderControl, dropdown: dropdownControl, key: keyControl, number: numberControl, text: textControl, chips: chipsControl,
    master: masterControl, segments: segmentsControl, accent: accentControl, color: colorControl };

function renderRow(row) {
    const control = CONTROLS[row.kind](ctx, row);
    const swatch = row.kind === 'toggle' && row.color ? colorControl(ctx, row, row.color) : null;
    const warn = row.hintAtMin ? h('span', { class: 'row-hint is-warn', hidden: true }, t(row.hintAtMin)) : null;
    const el = h('div', { class: `row kind-${row.kind}${row.indent ? ' is-sub' : ''}${row.stacked ? ' is-stacked' : ''}`, dataset: { row: row.path }, 'aria-disabled': 'false' },
        h('div', { class: 'row-label' }, h('span', { class: 'row-name' }, t(row.label)), row.hint ? h('span', { class: 'row-hint' }, t(row.hint)) : null, warn),
        h('div', { class: 'row-control' }, control.el, swatch?.el));
    if (row.kind === 'toggle' || row.kind === 'master') {
        el.addEventListener('click', (event) => {
            if (!event.target.closest('button, input')) control.el.click();
        });
    }
    app.live.push(() => {
        const disabled = Boolean(row.dep) && !store.get('profile', row.dep);
        el.setAttribute('aria-disabled', String(disabled));
        control.update(disabled);
        swatch?.update(disabled || !ctx.get(row));
        if (warn) warn.hidden = disabled || ctx.get(row) !== row.min;
    });
    return el;
}

function renderCard(tab, card, index) {
    const el = h('section', { class: 'card', style: `--i:${index}`, dataset: { card: card.title } },
        h('div', { class: 'card-head' }, h('span', { class: 'card-title' }, t(card.title))), h('div', { class: 'card-rows' }, card.rows.map(renderRow)));
    el.addEventListener('pointerenter', () => {
        app.group[tab.id] = card.group;
        updateTitle();
    });
    return el;
}

function renderWindow() {
    app.preview?.destroy();
    app.preview = null;
    app.live = [];
    const tab = TABS.find((entry) => entry.id === app.tab);
    app.group[tab.id] ??= tab.cards[0]?.group ?? 'GroupSlots';

    const columns = Array.from({ length: tab.columns }, () => h('div', { class: 'col' }));
    if (tab.custom === 'config') renderConfig(columns);
    else tab.cards.forEach((card, i) => columns[card.col].append(renderCard(tab, card, i)));
    if (tab.preview === 'items') app.preview = createItemList(itemDeps);
    else if (tab.preview) app.preview = createPreview(tab.preview, previewDeps);

    win.replaceChildren(
        h('div', { class: 'win-title' },
            h('span', { class: 'win-grip', html: icon('drag', 16) }), h('span', { class: 'win-icon', html: icon(tab.id, 18) }),
            h('h2', { id: 'win-heading' }, t(tab.name)), h('span', { class: 'crumb' }), h('span', { class: 'dirty', hidden: true }, t('Unsaved')), h('span', { class: 'spacer' }),
            h('button', { class: 'icon-btn', type: 'button', title: t('WindowCenter'), 'aria-label': t('WindowCenter'), html: icon('center', 16), onclick: centerWindow }),
            h('button', { class: 'icon-btn', type: 'button', title: t('WindowHide'), 'aria-label': t('WindowHide'), html: icon('close', 16), onclick: () => setVisible(false) }),
            h('button', { class: 'icon-btn', type: 'button', title: t('Quit'), 'aria-label': t('Quit'), dataset: { action: 'quit' }, html: icon('power', 16), onclick: quit })),
        h('div', { class: 'win-body' }, h('div', { class: `cards cols-${tab.columns}`, dataset: { tab: tab.id } }, columns), app.preview?.el),
        h('div', { class: 'win-foot' }, h('span', { class: 'foot-item' }, h('kbd', { class: 'foot-key' }), t('HintToggle')),
            h('span', { class: 'foot-item' }, h('kbd', { class: 'foot-quit' }), t('HintQuit')), h('span', { class: 'foot-item' }, t('HintDrag')),
            h('span', { class: 'spacer' }), h('span', { class: 'foot-sys' })));
    refresh();
    placeWindow();
}

function updateTitle() {
    const tab = TABS.find((entry) => entry.id === app.tab);
    const crumb = win.querySelector('.crumb'), dirty = win.querySelector('.dirty');
    if (!crumb) return;
    crumb.textContent = `${t(tab.name)} › ${t(app.group[tab.id])}`;
    dirty.hidden = !store.dirty;
    win.querySelector('.foot-key').textContent = keyLabel(store.get('prefs', 'overlayKey'));
    win.querySelector('.foot-quit').textContent = keyLabel(store.get('prefs', 'quitKey'));
    win.querySelector('.foot-sys').textContent = `${t('StatusSlot')} ${app.activeSlot || t('SlotNone')} · ${app.system.adapter} · ${app.system.frameMs.toFixed(1)} ms`;
}

function refresh() {
    for (const update of app.topLive) update();
    for (const update of app.live) update();
    markTab();
    updateTitle();
    app.preview?.update();
}

function placeWindow() {
    const top = topbar.offsetTop + topbar.offsetHeight + 12, width = win.offsetWidth, height = win.offsetHeight;
    const x = app.position ? clamp(app.position.x, 120 - width, innerWidth - 120) : Math.round((innerWidth - width) / 2);
    const y = app.position ? clamp(app.position.y, top, Math.max(top, innerHeight - 48)) : Math.round(top + Math.max(0, innerHeight - top - height) / 2);
    win.style.left = `${x}px`;
    win.style.top = `${y}px`;
}

function centerWindow() {
    app.position = null;
    placeWindow();
    bridge.send({ type: 'window', centered: true });
}

let drag = null;
win.addEventListener('pointerdown', (event) => {
    if (event.button !== 0 || !event.target.closest('.win-title') || event.target.closest('button')) return;
    const r = win.getBoundingClientRect();
    drag = { dx: event.clientX - r.left, dy: event.clientY - r.top, moved: false };
    win.setPointerCapture(event.pointerId);
});
win.addEventListener('pointermove', (event) => {
    if (!drag) return;
    drag.moved = true;
    win.classList.add('is-dragging');
    app.position = { x: event.clientX - drag.dx, y: event.clientY - drag.dy };
    placeWindow();
});
const endDrag = () => {
    if (!drag) return;
    const moved = drag.moved;
    drag = null;
    win.classList.remove('is-dragging');
    if (!moved) return;
    const r = win.getBoundingClientRect();
    app.position = { x: Math.round(r.left), y: Math.round(r.top) };
    bridge.send({ type: 'window', x: app.position.x, y: app.position.y });
};
win.addEventListener('pointerup', endDrag);
win.addEventListener('pointercancel', endDrag);
win.addEventListener('dblclick', (event) => {
    // Der Zeiger ist während des Klicks am Fenster gebunden, das Ziel ist dann das Fenster selbst: über die Lage prüfen.
    const under = document.elementFromPoint(event.clientX, event.clientY);
    if (under?.closest('.win-title') && !under.closest('button')) centerWindow();
});
addEventListener('resize', placeWindow);

// ---------------------------------------------------------------- Tab Konfiguration

function modal({ title, text, value, confirm, danger = false }) {
    return new Promise((resolve) => {
        const input = value === undefined ? null : h('input', { class: 'text', type: 'text', maxlength: '40', value, placeholder: t('SlotNamePlaceholder'), 'aria-label': t('SlotName') });
        const error = h('p', { class: 'modal-error', hidden: true }, t('SlotNameInvalid'));
        const close = (result) => {
            app.modal = null;
            scrim.remove();
            resolve(result);
        };
        const accept = () => {
            if (!input) return close(true);
            const name = input.value.trim();
            if (!name || name.length > 40 || /[\\/:*?"<>|]/.test(name) || app.slots.some((slot) => slot.name === name)) return void (error.hidden = false);
            close(name);
        };
        const ok = button(confirm, { style: danger ? 'danger' : 'primary', onclick: accept });
        const scrim = h('div', { class: 'scrim', onpointerdown: (event) => event.target === scrim && close(null) },
            h('div', { class: 'modal', role: 'dialog', 'aria-modal': 'true', 'aria-label': title }, h('h3', {}, title), text ? h('p', {}, text) : null, input,
                input ? h('p', { class: 'modal-hint' }, t('SlotNameRules')) : null, error, h('div', { class: 'modal-actions' }, button(t('Cancel'), { onclick: () => close(null) }), ok)));
        scrim.addEventListener('keydown', (event) => {
            if (event.key === 'Escape') {
                event.stopPropagation();
                close(null);
            } else if (event.key === 'Enter' && event.target === input) accept();
        });
        document.getElementById('layers').append(scrim);
        app.modal = { close };
        (input ?? ok).focus();
        input?.select();
    });
}

function renderConfig(columns) {
    const selected = () => app.slots.find((slot) => slot.name === app.selectedSlot) ?? null;
    const send = (action, extra = {}) => bridge.send({ type: 'slot', action, name: app.selectedSlot, ...extra });
    const list = h('div', { class: 'slot-list', role: 'listbox', 'aria-label': t('CardSlots') });
    const count = h('span', { class: 'card-count' });
    const needsSlot = [];
    const act = (label, iconName, handler, style = 'secondary', id = label) => {
        const el = button(t(label), { iconName, style, onclick: handler });
        el.dataset.row = id;
        return el;
    };
    const saveAs = act('SaveAsNew', 'plus', async () => {
        const name = await modal({ title: t('NewSlotTitle'), value: '', confirm: t('Save') });
        if (name) bridge.send({ type: 'slot', action: 'saveAs', name, profile: store.snapshot('profile') });
    }, 'primary');
    const actions = [
        act('Save', 'save', () => send('save', { profile: store.snapshot('profile') })), act('Load', 'folder', () => send('load')),
        act('Rename', 'pencil', async () => {
            const to = await modal({ title: t('RenameTitle'), value: app.selectedSlot, confirm: t('Rename') });
            if (to) send('rename', { to });
        }),
        act('Duplicate', 'copy', () => send('duplicate', { to: `${app.selectedSlot} ${t('CopySuffix')}` })),
        act('Delete', 'trash', async () => {
            if (await modal({ title: t('DeleteTitle'), text: t('DeleteText'), confirm: t('Delete'), danger: true })) send('delete');
        }, 'danger'),
    ];
    needsSlot.push(...actions);
    const fileRow = h('div', { class: 'slot-actions', dataset: { row: 'OpenProfile' } }, button(t('Import'), { iconName: 'import', onclick: () => bridge.send({ type: 'import' }) }),
        button(t('Export'), { iconName: 'export', onclick: () => bridge.send({ type: 'export', name: app.selectedSlot }) }),
        button(t('OpenProfile'), { iconName: 'folder', onclick: () => bridge.send({ type: 'openProfile' }) }));

    columns[0].append(
        h('section', { class: 'card card-grow', style: '--i:0', dataset: { card: 'CardSlots' } }, h('div', { class: 'card-head' }, h('span', { class: 'card-title' }, t('CardSlots')), count),
            h('div', { class: 'slot-actions' }, saveAs, actions),
            h('div', { class: 'slot-head' }, h('span', {}, t('ColName')), h('span', {}, t('ColModified')), h('span', {}, t('ColSchema')), h('span', {}, t('ColStatus'))), list),
        h('section', { class: 'card', style: '--i:1', dataset: { card: 'CardFile' } }, h('div', { class: 'card-head' }, h('span', { class: 'card-title' }, t('CardFile'))), fileRow));

    // Angemeldet zeigt die Karte das Discord-Profil; sonst, was der Host über den Benutzer weiß.
    const user = app.user ?? { name: '', initials: '', id: '', role: 'RoleUser' };
    const discord = getStoredProfile();
    const name = discord ? discord.displayName || discord.username : user.name;
    const picture = discord?.avatarUrl
        ? h('img', { class: 'profile-avatar', src: discord.avatarUrl, alt: '', width: 42, height: 42 })
        : h('span', { class: 'profile-avatar' }, discord ? initialsOf(name) : user.initials);
    columns[1].append(h('section', { class: 'card', style: '--i:2', dataset: { card: 'CardProfile' } }, h('div', { class: 'card-head' }, h('span', { class: 'card-title' }, t('CardProfile'))),
        h('div', { class: 'profile', dataset: { source: discord ? 'discord' : 'host' } }, picture,
            h('div', { class: 'profile-text' }, h('span', { class: 'profile-name' }, name), h('span', { class: 'profile-id' }, discord ? `@${discord.username} · ID ${discord.id}` : `ID ${user.id}`)),
            discord ? h('span', { class: 'badge badge-discord' }, 'Discord') : h('span', { class: 'badge' }, t(user.role))),
        h('div', { class: 'card-rows' }, app.stats.map(([label, value]) => h('div', { class: 'kv' }, h('span', {}, t(label)), h('span', { class: 'kv-value' }, value))))));

    app.live.push(() => {
        if (!selected()) app.selectedSlot = app.slots.some((slot) => slot.name === app.activeSlot) ? app.activeSlot : app.slots[0]?.name ?? '';
        count.textContent = String(app.slots.length);
        for (const el of needsSlot) el.disabled = !selected();
        list.replaceChildren(...(app.slots.length
            ? app.slots.map((slot) => h('div', { class: 'slot' + (slot.name === app.activeSlot ? ' is-loaded' : ''), role: 'option', tabindex: '0', 'aria-selected': String(slot.name === app.selectedSlot),
                onclick: () => {
                    app.selectedSlot = slot.name;
                    refresh();
                },
                ondblclick: () => bridge.send({ type: 'slot', action: 'load', name: slot.name }) },
            h('span', { class: 'slot-name' }, slot.name), h('span', { class: 'slot-date' }, slot.modified), h('span', { class: 'slot-schema' }, `v${slot.schema}`),
            h('span', { class: `slot-status ${slot.status === 'SlotValid' ? 'ok' : 'warn'}` }, t(slot.status))))
            : [h('div', { class: 'empty' }, h('strong', {}, t('NoSlotsTitle')), h('span', {}, t('NoSlotsText')))]));
    });
}

// ---------------------------------------------------------------- Meldungen, Sichtbarkeit, Tasten

async function quit() {
    if (await modal({ title: t('QuitTitle'), text: t('QuitText'), confirm: t('Quit'), danger: true })) bridge.send({ type: 'quit' });
}

function toast(text, tone = 'ok') {
    if (store.get('prefs', 'notifications') === false) return;
    const el = h('div', { class: `toast tone-${tone}` }, h('span', { class: 'toast-dot' }), text);
    document.getElementById('toasts').append(el);
    setTimeout(() => el.classList.add('is-leaving'), 2800);
    setTimeout(() => el.remove(), 3200);
}

const particlesWanted = () => app.visible && !app.loginRender && store.get('prefs', 'particles') !== false && !store.get('prefs', 'reduceMotion') && !store.get('prefs', 'highContrast');

function setVisible(value, notify = true) {
    if (app.visible === value) return;
    app.visible = value;
    overlay.classList.toggle('is-hidden', !value);
    closePopover();
    app.modal?.close(null);
    if (notify) bridge.send({ type: 'visible', value });
    particles.setEnabled(particlesWanted());
    app.preview?.update();
}

function applyPrefs(rerender) {
    const prefs = store.view('prefs');
    setLanguage(prefs.language);
    applyTheme(prefs);
    particles.setColor(getComputedStyle(document.documentElement).getPropertyValue('--accent-rgb').trim());
    particles.setEnabled(particlesWanted());
    if (rerender) {
        renderTopbar();
        renderWindow();
    }
}

document.addEventListener('keydown', (event) => {
    if (isCapturing()) return;
    const name = keyName(event), plain = !event.ctrlKey && !event.altKey && !event.metaKey;
    if (plain && name === store.get('prefs', 'overlayKey')) {
        event.preventDefault();
        setVisible(!app.visible);
        return;
    }
    // Beendet das Overlay ganz, ohne Rückfrage – außer beim Tippen, wo Ende den Cursor bewegt. Im Host fängt die
    // globale Taste das schon vorher ab.
    if (plain && name === store.get('prefs', 'quitKey') && !event.target.matches?.('input, textarea')) {
        event.preventDefault();
        bridge.send({ type: 'quit' });
        return;
    }
    if (!app.visible || app.modal) return;
    if (event.ctrlKey && event.key.toLowerCase() === 'k') {
        event.preventDefault();
        document.getElementById('search').focus();
        return;
    }
    if (event.key === 'Escape') {
        if (popoverOpen()) closePopover();
        else document.activeElement?.blur?.();
        return;
    }
    if (!plain || popoverOpen() || event.target.matches?.('input, textarea')) return;
    const hotkeys = store.get('prefs', 'hotkeys') ?? [];
    if (name === hotkeys[0]) document.getElementById('search').focus();
    else if (name === hotkeys[1]) stepTab(1);
    else if (name === hotkeys[2]) stepTab(-1);
    else if (name === hotkeys[3]) store.set('prefs', 'reduceMotion', !store.get('prefs', 'reduceMotion'));
    else return;
    event.preventDefault();
});

// ---------------------------------------------------------------- Host

function receive(message) {
    switch (message.type) {
        case 'init':
            if (message.system) app.system = { ...app.system, ...message.system };
            if (message.slots) app.slots = message.slots;
            if (message.activeSlot !== undefined) app.activeSlot = message.activeSlot;
            if (message.user) app.user = message.user;
            if (message.stats) app.stats = message.stats;
            // Gemerkte Lage des Fensters, bevor gezeichnet wird.
            app.position = message.prefs.menuCentered === false ? { x: message.prefs.menuX ?? 0, y: message.prefs.menuY ?? 0 } : null;
            store.replace('profile', message.profile);
            store.replace('prefs', { blurStrength: 0.6, glassOpacity: 0.86, ...message.prefs });
            if (app.loginLanguage !== undefined) store.set('prefs', 'language', app.loginLanguage);
            window.nexus.ready = true;
            app.loginRender?.();
            break;
        case 'prefs':
            store.replace('prefs', { blurStrength: 0.6, glassOpacity: 0.86, ...message.prefs });
            break;
        case 'profile':
            store.replace('profile', message.profile);
            if (message.slot !== undefined) app.activeSlot = message.slot;
            refresh();
            break;
        case 'saved':
            store.markClean();
            break;
        case 'slots':
            app.slots = message.slots;
            if (message.activeSlot !== undefined) app.activeSlot = message.activeSlot;
            refresh();
            break;
        case 'visible':
            setVisible(Boolean(message.value), false);
            break;
        case 'stats':
            app.system.frameMs = message.frameMs ?? app.system.frameMs;
            for (const update of app.topLive) update();
            updateTitle();
            break;
        case 'auth':
            app.authWait?.(message);
            break;
        case 'notice':
            toast(`${t(message.text)}${message.detail ? `: ${message.detail}` : ''}`, message.tone ?? 'ok');
            break;
        default:
            break;
    }
}

const bridge = createBridge(receive);
window.nexus = { ready: false, store, sent: bridge.sent, receive, particles, missingStrings, items };

// Im Host liegt das Fenster über dem ganzen Bildschirm. Damit Browser, Desktop und Spiel daneben bedienbar bleiben,
// meldet die Oberfläche, wo sie etwas zeigt; der Host schneidet sein Fenster darauf zu (SetWindowRgn). Rechtecke in
// Gerätepixeln, mit Rand für die Schatten. Ein offener Dialog sperrt bewusst den ganzen Bildschirm.
const REGION_SHADOW = 18;
let regionKey = '', regionQueued = false;
function reportRegion() {
    if (!bridge.hosted || regionQueued) return;
    regionQueued = true;
    requestAnimationFrame(() => {
        regionQueued = false;
        const scale = devicePixelRatio || 1, rects = [];
        const add = (el, pad = REGION_SHADOW) => {
            if (!el?.getClientRects().length) return;
            const r = el.getBoundingClientRect();
            const x = Math.max(0, Math.floor((r.left - pad) * scale)), y = Math.max(0, Math.floor((r.top - pad) * scale));
            rects.push([x, y, Math.ceil((r.right + pad) * scale) - x, Math.ceil((r.bottom + pad) * scale) - y]);
        };
        const gate = document.getElementById('login-gate');
        if (document.querySelector('.scrim')) {
            rects.push([0, 0, Math.ceil(innerWidth * scale), Math.ceil(innerHeight * scale)]);
        } else {
            if (!gate.hidden) add(gate.querySelector('.login-card'), 40);
            if (!overlay.hidden && app.visible) {
                add(topbar);
                add(win);
            }
            for (const el of document.querySelectorAll('.popover, .search-results:not([hidden]), .toast')) add(el, 12);
        }
        const key = JSON.stringify(rects);
        if (key === regionKey) return;
        regionKey = key;
        bridge.send({ type: 'region', rects });
    });
}
if (bridge.hosted) {
    new MutationObserver(reportRegion).observe(document.body, { subtree: true, childList: true, attributes: true, attributeFilter: ['style', 'class', 'hidden'] });
    addEventListener('resize', reportRegion);
    document.addEventListener('animationend', reportRegion, true);
    document.addEventListener('transitionend', reportRegion, true);
}

store.subscribe((change) => {
    if (change.origin === 'ui' && change.path !== '*') bridge.send({ type: 'set', store: change.store, path: change.path, value: change.value });
    if (change.store === 'prefs') applyPrefs(change.path === '*' || change.path === 'language');
    else if (change.path === '*' && topbar.childElementCount === 0) return;  // Profil kommt vor den Einstellungen: erst danach zeichnen
    refresh();
});


// Im Host meldet der C++-Anmeldeablauf seinen Stand als Nachricht "auth" (siehe src/host/WebMain.cpp).
function hostLogin(set) {
    return new Promise((resolve) => {
        app.authWait = (message) => {
            if (message.phase === 'waiting') set({ status: 'LoginWaiting' });
            if (message.phase === 'signedIn' && message.profile) resolve(message.profile);
            else if (message.phase === 'failed') resolve({ error: message.error || 'LoginErrProtocol' });
            else if (message.phase === 'signedOut') resolve({ error: 'LoginErrDenied' });
            else return;
            app.authWait = null;
        };
        bridge.send({ type: 'login' });
    });
}

const LOGIN_ERRORS = { network: 'LoginErrNetwork', rate_limited: 'LoginErrRate', auth_start_failed: 'LoginErrConfig', expired: 'LoginErrExpired', denied: 'LoginErrDenied' };

// Anmeldeschirm vor dem Overlay. Die hier gewählte Sprache gilt, bis der Host seine Einstellungen schickt;
// danach wird sie in die Einstellungen übernommen (siehe receive/init).
async function showLoginGate() {
    return new Promise((resolve) => {
        const gate = document.getElementById('login-gate');
        const statusEl = gate.querySelector('.login-status');
        const btn = gate.querySelector('.login-btn');
        const lang = gate.querySelector('.login-lang');
        let state = { busy: false, status: '', error: false, failed: false };

        const render = () => {
            gate.querySelector('.login-title').textContent = t('LoginTitle');
            gate.querySelector('.login-body').textContent = t('LoginBody');
            gate.querySelector('.login-btn-label').textContent = t(state.failed && !state.busy ? 'LoginRetry' : 'LoginButton');
            gate.querySelector('.login-note').innerHTML = `${icon('lock', 13)}<span>${t('LoginFooter')}</span>`;
            const keys = gate.querySelector('.login-keys');
            keys.replaceChildren(h('kbd', {}, keyLabel(store.get('prefs', 'overlayKey') ?? 'Insert')), ` ${t('HintToggle')}`, h('span', { class: 'login-keys-sep' }, '·'),
                h('kbd', {}, keyLabel(store.get('prefs', 'quitKey') ?? 'End')), ` ${t('HintQuit')}`);
            gate.querySelector('.login-version').textContent = app.system.version ? `Overlay · v${app.system.version}` : 'Overlay';
            lang.replaceChildren(...langButtons(app.loginLanguage ?? store.get('prefs', 'language') ?? 1, (value) => {
                // Vor der Verbindung zum Host merken, danach direkt in die Einstellungen.
                if (window.nexus.ready) store.set('prefs', 'language', value);
                else {
                    app.loginLanguage = value;
                    setLanguage(value);
                }
                render();
            }, '.login-lang'));
            btn.disabled = state.busy;
            btn.classList.toggle('is-busy', state.busy);
            statusEl.textContent = state.status ? t(state.status) : '';
            statusEl.classList.toggle('is-error', state.error);
        };
        const set = (next) => {
            state = { ...state, ...next };
            render();
        };

        gate.querySelector('.login-mark').innerHTML = logo(44);
        gate.hidden = false;
        overlay.hidden = true;
        app.loginRender = render;
        particles.setEnabled(false);
        render();
        // Tab bleibt im Dialog: vom letzten Element zurück zum ersten und umgekehrt.
        gate.onkeydown = (event) => {
            if (event.key !== 'Tab') return;
            const stops = [...gate.querySelectorAll('button:not(:disabled)')].filter((el) => el.tabIndex >= 0);
            const at = stops.indexOf(document.activeElement);
            if (at === -1 || (event.shiftKey ? at === 0 : at === stops.length - 1)) {
                event.preventDefault();
                stops.at(event.shiftKey ? -1 : 0)?.focus();
            }
        };

        btn.onclick = async () => {
            set({ busy: true, status: 'LoginStarting', error: false });
            let last = '';
            try {
                const profile = bridge.hosted ? await hostLogin(set) : await loginWithDiscord((status) => {
                    last = status;
                    if (status === 'pending') set({ status: 'LoginWaiting' });
                });
                if (profile?.error) {
                    set({ busy: false, failed: true, error: true, status: profile.error });
                    return;
                }
                if (profile) {
                    storeProfile(profile);
                    gate.hidden = true;
                    overlay.hidden = false;
                    app.loginRender = null;
                    particles.setEnabled(particlesWanted());
                    // Aufgebaut wurde hinter dem Anmeldeschirm, solange das Overlay verborgen war (ohne Maße):
                    // jetzt neu zeichnen und das Fenster ausrichten.
                    renderTopbar();
                    renderWindow();
                    resolve();
                    return;
                }
                set({ busy: false, failed: true, error: true, status: LOGIN_ERRORS[last] ?? 'LoginErrDenied' });
            } catch (err) {
                set({ busy: false, failed: true, error: true, status: LOGIN_ERRORS[err.message] ?? 'LoginErrProtocol' });
            }
        };
    });
}

if (bridge.hosted) document.documentElement.classList.add('hosted');
if (!bridge.hosted) {
    document.documentElement.classList.add('standalone');
    // ?scene=0: ohne Platzhalter-Spielbild, die Seite bleibt durchsichtig wie im Host. ?scene=snow: helles Bild zum Prüfen der Lesbarkeit.
    const scene = new URLSearchParams(location.search).get('scene');
    if (scene === '0') document.documentElement.classList.add('no-scene');
    if (scene === 'snow') document.documentElement.classList.add('scene-snow');
    bridge.attachMock(await createMock(receive));
}
// Erst verbinden, dann anmelden: so kennt der Anmeldeschirm Version und gespeicherte Sprache. Das Overlay bleibt bis zur
// Anmeldung verborgen.
const signIn = !getStoredProfile();
if (signIn) overlay.hidden = true;
bridge.send({ type: 'ready' });
loadItems('../assets/data/items.json').then(refresh);
if (signIn) await showLoginGate();
