// Gegenstandsliste des Loot-Tabs: alle Gegenstände aus assets/data/items.json (von DZPage, siehe
// tools/fetch_dzpage_items.py), durchsuchbar, mit Einzelauswahl. Ein Gegenstand ist aktiv, wenn die Filter
// des Profils ihn erfassen (Kategorie, Mindest-Tier, Suchbegriffe) oder wenn er einzeln gewählt ist.
import { h } from './dom.js';
import { t } from './i18n.js';
import { icon } from './icons.js';

const ROW = 30, MAX_PICKED = 256;
let loading = null, loaded = [];

export function loadItems(url) {
    loading ??= fetch(url).then((response) => response.json()).then((data) => {
        loaded = data.items.map((item) => ({ ...item, hay: `${item.class} ${item.en} ${item.de}`.toLowerCase() }));
        return loaded;
    });
    return loading;
}
export const items = () => loaded;

const terms = (filter) => (filter ?? '').toLowerCase().split(/\s+/).filter(Boolean);
// Mindest-Tier und Suchbegriffe ("-wort" schließt aus). Gegenstände ohne Tier-Angabe zählen als Tier 1.
const passes = (item, loot, words) => (item.tier || 1) >= loot.minTier && words.every((word) => (word.startsWith('-') ? word.length === 1 || !item.hay.includes(word.slice(1)) : item.hay.includes(word)));

export function itemStats(loot) {
    const words = terms(loot.filter), picked = new Set(loot.items), perCategory = new Array(loot.categories.length).fill(0);
    let active = 0;
    for (const item of loaded) {
        const ok = passes(item, loot, words);
        if (ok) ++perCategory[item.category];
        if ((ok && loot.categories[item.category]) || picked.has(item.class)) ++active;
    }
    return { perCategory, active, picked: picked.size };
}

// deps: loot() liefert profile.loot, language() 'de' oder 'en', pick(liste) schreibt loot.items, warn(text) meldet.
export function createItemList(deps) {
    let query = '', onlyPicked = false, shown = [], state = '';
    const name = (item) => item[deps.language()] || item.en || item.de || item.class;

    const active = h('b', { dataset: { count: 'active' } }, '0'), picked = h('b', { dataset: { count: 'picked' } }, '0');
    const search = h('input', { class: 'text item-search', type: 'search', placeholder: t('ItemSearch'), 'aria-label': t('ItemSearch'), autocomplete: 'off', spellcheck: 'false' });
    const only = h('button', { class: 'chip item-only', type: 'button', 'aria-pressed': 'false' }, h('span', { class: 'chip-dot' }), t('OnlyPicked'));
    const space = h('div', { class: 'item-space' });
    const list = h('div', { class: 'item-list', role: 'group', 'aria-label': t('CardItems'), title: t('ItemPickTip') }, space);
    const el = h('aside', { class: 'preview card card-grow', dataset: { card: 'CardItems' } },
        h('div', { class: 'card-head' }, h('span', { class: 'card-title' }, t('CardItems')),
            h('span', { class: 'item-count' }, active, ` ${t('ItemsActive')} · `, picked, ` ${t('ItemsPicked')}`)),
        h('div', { class: 'item-tools' }, search, only), list);

    const toggle = (item) => {
        const current = deps.loot().items;
        if (current.includes(item.class)) return deps.pick(current.filter((entry) => entry !== item.class));
        if (current.length >= MAX_PICKED) return deps.warn(t('ItemsFull'));
        deps.pick([...current, item.class]);
    };

    // Nur die sichtbaren Zeilen stehen im Dokument; der Platzhalter trägt die volle Höhe.
    const draw = () => {
        const loot = deps.loot(), words = terms(loot.filter), chosen = new Set(loot.items);
        const first = Math.max(0, Math.floor(list.scrollTop / ROW) - 4), last = Math.min(shown.length, first + Math.ceil(list.clientHeight / ROW) + 8);
        const rows = [];
        for (let i = first; i < last; ++i) {
            const item = shown[i], isPicked = chosen.has(item.class), isActive = isPicked || (loot.categories[item.category] && passes(item, loot, words));
            rows.push(h('button', { class: `item-row${isActive ? ' is-active' : ''}`, type: 'button', role: 'checkbox', 'aria-checked': String(isPicked), style: `top:${i * ROW}px`, onclick: () => toggle(item) },
                h('span', { class: 'item-check', html: icon('check', 12) }),
                h('span', { class: 'item-text' }, h('span', { class: 'item-name' }, name(item)), h('span', { class: 'item-class' }, item.class)),
                item.tier ? h('span', { class: `tier tier-${item.tier}` }, item.tier === 5 ? 'U' : `T${item.tier}`) : null));
        }
        space.replaceChildren(...rows);
        if (shown.length === 0) space.append(h('p', { class: 'empty' }, t(loaded.length ? 'NoItems' : 'ItemsLoading')));
    };

    // Reihenfolge: ohne Suche nach Kategorie und Name; mit Suche der beste Treffer zuerst.
    const rebuild = () => {
        const loot = deps.loot(), chosen = new Set(loot.items), q = query.trim().toLowerCase();
        let result = loaded;
        if (onlyPicked) result = result.filter((item) => chosen.has(item.class));
        if (q) {
            const rank = (item) => {
                const cls = item.class.toLowerCase(), label = name(item).toLowerCase();
                return cls === q || label === q ? 0 : cls.startsWith(q) || label.startsWith(q) ? 1 : 2;
            };
            result = result.filter((item) => item.hay.includes(q)).map((item) => [rank(item), item]).sort((a, b) => a[0] - b[0] || name(a[1]).localeCompare(name(b[1]))).map((entry) => entry[1]);
        }
        shown = result;
        space.style.height = `${shown.length * ROW}px`;
    };

    search.addEventListener('input', () => {
        query = search.value;
        list.scrollTop = 0;
        state = '';
        api.update();
    });
    search.addEventListener('keydown', (event) => {
        if (event.key === 'Escape' && search.value) {
            event.stopPropagation();
            search.value = query = '';
            state = '';
            api.update();
        }
    });
    only.addEventListener('click', () => {
        onlyPicked = !onlyPicked;
        only.setAttribute('aria-pressed', String(onlyPicked));
        list.scrollTop = 0;
        state = '';
        api.update();
    });
    list.addEventListener('scroll', draw, { passive: true });

    const api = {
        el,
        update() {
            const loot = deps.loot();
            // Die Liste selbst ändert sich nur mit Suche, Sprache, Auswahl-Filter oder geladenen Daten.
            const next = `${query}|${onlyPicked}|${deps.language()}|${loaded.length}|${onlyPicked ? loot.items.join(',') : ''}`;
            if (next !== state) {
                state = next;
                rebuild();
            }
            const stats = itemStats(loot);
            active.textContent = String(stats.active);
            picked.textContent = String(stats.picked);
            draw();
        },
        destroy() {},
    };
    return api;
}
