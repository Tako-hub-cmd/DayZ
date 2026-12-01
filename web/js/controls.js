// Eigene Controls. Jedes liefert { el, update() }: el ist das DOM-Element, update() liest den Wert neu
// aus dem Zustand. Geändert wird ausschließlich über ctx.set(...), nie am Zustand vorbei.
import { clamp, h } from './dom.js';
import { currentLanguage, t } from './i18n.js';
import { icon } from './icons.js';
import { ACCENT_PRESETS } from './theme.js';

const SWATCHES = ['#FF3355', '#ECEDF2', '#FFB347', '#3DDC97', '#868694', '#00E5FF', '#FF2BD6', '#9D6BFF', '#7CFF3A', '#E0A458', '#4FA97A', '#FFFFFF'];

let openPopover = null;

export function closePopover() {
    openPopover?.close();
}
export const popoverOpen = () => openPopover !== null;

// Schwebende Ebene unter einem Anker. Esc und Klick außerhalb schließen; der Fokus geht zurück an den Anker.
function popover(anchor, content, { width } = {}) {
    closePopover();
    const layer = document.getElementById('layers');
    const el = h('div', { class: 'popover', role: 'presentation' }, content);
    layer.append(el);
    const a = anchor.getBoundingClientRect();
    el.style.minWidth = `${width ?? a.width}px`;
    const size = el.getBoundingClientRect();
    const below = a.bottom + 6 + size.height <= innerHeight - 8;
    el.style.left = `${clamp(a.left, 8, innerWidth - size.width - 8)}px`;
    el.style.top = `${below ? a.bottom + 6 : a.top - 6 - size.height}px`;
    el.dataset.side = below ? 'below' : 'above';
    const onDown = (event) => {
        if (!el.contains(event.target) && !anchor.contains(event.target)) api.close();
    };
    const api = {
        el,
        close(refocus = false) {
            if (openPopover !== api) return;
            openPopover = null;
            document.removeEventListener('pointerdown', onDown, true);
            el.remove();
            anchor.setAttribute('aria-expanded', 'false');
            if (refocus) anchor.focus();
        },
    };
    document.addEventListener('pointerdown', onDown, true);
    anchor.setAttribute('aria-expanded', 'true');
    openPopover = api;
    return api;
}

export function toggleControl(ctx, row) {
    const el = h('button', { class: 'toggle', type: 'button', role: 'switch', 'aria-label': t(row.label) }, h('span', { class: 'toggle-thumb' }));
    const change = (value) => {
        if (el.disabled || ctx.get(row) === value) return;
        ctx.set(row, value);
        if (value) ctx.sparks(el);
    };
    el.addEventListener('click', () => change(!ctx.get(row)));
    el.addEventListener('keydown', (event) => {
        if (event.key === 'ArrowLeft') change(false);
        else if (event.key === 'ArrowRight') change(true);
        else return;
        event.preventDefault();
    });
    return {
        el,
        update(disabled) {
            el.setAttribute('aria-checked', String(Boolean(ctx.get(row))));
            el.disabled = disabled;
        },
    };
}

const snap = (value, row) => {
    const stepped = row.min + Math.round((value - row.min) / row.step) * row.step;
    return clamp(Number(stepped.toFixed(4)), row.min, row.max);
};
const shown = (value, row) => value.toFixed(row.decimals ?? 0);

// Regler mit Verlauf, leuchtendem Knopf und Wert-Blase beim Ziehen. Daneben ein Zahlenfeld zur Direkteingabe.
export function sliderControl(ctx, row, { field = true } = {}) {
    const scale = row.scale ?? 1;
    const read = () => (ctx.get(row) ?? row.min / scale) * scale;
    const write = (value) => ctx.set(row, Number((snap(value, row) / scale).toFixed(4)));

    const fill = h('span', { class: 'slider-fill' });
    const thumb = h('span', { class: 'slider-thumb' });
    const bubble = h('span', { class: 'slider-bubble', hidden: true });
    const track = h('div', { class: 'slider', role: 'slider', tabindex: '0', 'aria-label': t(row.label), 'aria-valuemin': row.min, 'aria-valuemax': row.max },
        h('span', { class: 'slider-track' }, fill), thumb, bubble);
    const input = field ? h('input', { class: 'num', type: 'text', inputmode: 'decimal', 'aria-label': t(row.label), autocomplete: 'off', spellcheck: 'false' }) : null;
    const unit = field && row.unit ? h('span', { class: 'num-unit' }, row.unit) : null;
    const el = h('div', { class: 'slider-wrap' }, track, field ? h('label', { class: 'num-box' }, input, unit) : null);

    const fromPointer = (event) => {
        const r = track.getBoundingClientRect();
        const inset = 8;
        write(row.min + clamp((event.clientX - r.left - inset) / (r.width - inset * 2), 0, 1) * (row.max - row.min));
    };
    track.addEventListener('pointerdown', (event) => {
        if (track.getAttribute('aria-disabled') === 'true' || event.button !== 0) return;
        track.setPointerCapture(event.pointerId);
        track.dataset.dragging = 'true';
        bubble.hidden = false;
        fromPointer(event);
        track.focus();
    });
    track.addEventListener('pointermove', (event) => track.dataset.dragging === 'true' && fromPointer(event));
    const release = () => {
        delete track.dataset.dragging;
        bubble.hidden = true;
    };
    track.addEventListener('pointerup', release);
    track.addEventListener('pointercancel', release);
    track.addEventListener('keydown', (event) => {
        if (track.getAttribute('aria-disabled') === 'true') return;
        const big = row.step * 10, small = event.shiftKey ? big : row.step, value = read();
        const next = { ArrowLeft: value - small, ArrowDown: value - small, ArrowRight: value + small, ArrowUp: value + small,
            PageDown: value - big, PageUp: value + big, Home: row.min, End: row.max }[event.key];
        if (next === undefined) return;
        event.preventDefault();
        write(next);
    });
    if (input) {
        const commit = () => {
            const parsed = Number.parseFloat(input.value.replace(',', '.'));
            if (Number.isFinite(parsed)) write(parsed);
            input.value = shown(read(), row);
        };
        input.addEventListener('keydown', (event) => {
            if (event.key === 'Enter') commit();
            else if (event.key === 'Escape') {
                input.value = shown(read(), row);
                input.blur();
                event.stopPropagation();
            } else if (event.key === 'ArrowUp' || event.key === 'ArrowDown') {
                event.preventDefault();
                write(read() + (event.key === 'ArrowUp' ? 1 : -1) * row.step * (event.shiftKey ? 10 : 1));
            }
        });
        input.addEventListener('blur', commit);
        input.addEventListener('focus', () => input.select());
    }
    return {
        el,
        update(disabled) {
            const value = clamp(read(), row.min, row.max);
            const k = (value - row.min) / (row.max - row.min);
            track.style.setProperty('--k', String(k));
            track.setAttribute('aria-valuenow', String(Number(value.toFixed(4))));
            track.setAttribute('aria-valuetext', `${shown(value, row)} ${row.unit ?? ''}`.trim());
            track.setAttribute('aria-disabled', String(Boolean(disabled)));
            track.tabIndex = disabled ? -1 : 0;
            bubble.textContent = `${shown(value, row)}${row.unit ? ' ' + row.unit : ''}`;
            if (input) {
                if (document.activeElement !== input) input.value = shown(value, row);
                input.disabled = disabled;
            }
        },
    };
}

export function numberControl(ctx, row) {
    const input = h('input', { class: 'num', type: 'text', inputmode: 'numeric', 'aria-label': t(row.label), autocomplete: 'off' });
    const write = (value) => ctx.set(row, clamp(Math.round(value / row.step) * row.step, row.min, row.max));
    const commit = () => {
        const parsed = Number.parseFloat(input.value.replace(',', '.'));
        if (Number.isFinite(parsed)) write(parsed);
        input.value = String(ctx.get(row));
    };
    const stepBy = (dir) => () => write((ctx.get(row) ?? row.min) + dir * row.step);
    input.addEventListener('keydown', (event) => {
        if (event.key === 'Enter') commit();
        else if (event.key === 'ArrowUp' || event.key === 'ArrowDown') {
            event.preventDefault();
            stepBy(event.key === 'ArrowUp' ? 1 : -1)();
        }
    });
    input.addEventListener('blur', commit);
    const el = h('div', { class: 'stepper' },
        h('button', { class: 'ghost-btn', type: 'button', tabindex: '-1', 'aria-label': '−', onclick: stepBy(-1) }, '−'),
        h('label', { class: 'num-box' }, input, row.unit ? h('span', { class: 'num-unit' }, row.unit) : null),
        h('button', { class: 'ghost-btn', type: 'button', tabindex: '-1', 'aria-label': '+', onclick: stepBy(1) }, '+'));
    return {
        el,
        update(disabled) {
            if (document.activeElement !== input) input.value = String(ctx.get(row));
            input.disabled = disabled;
        },
    };
}

export function dropdownControl(ctx, row) {
    const label = h('span', { class: 'dropdown-label' });
    const el = h('button', { class: 'dropdown', type: 'button', 'aria-haspopup': 'listbox', 'aria-expanded': 'false', 'aria-label': t(row.label) }, label, h('span', { class: 'dropdown-caret', html: icon('chevron', 14) }));
    const items = () => (row.source ? ctx.source(row.source) : row.items.map((item, i) => (row.literal || (row.literalFrom !== undefined && i >= row.literalFrom) ? item : t(item))));
    const open = () => {
        const names = items();
        let active = clamp(ctx.get(row) ?? 0, 0, names.length - 1);
        const list = h('div', { class: 'listbox', role: 'listbox', tabindex: '-1' },
            names.map((name, i) => h('div', { class: 'option', role: 'option', dataset: { index: i }, 'aria-selected': String(i === active) }, h('span', {}, name), h('span', { class: 'option-check', html: icon('check', 14) }))));
        const pop = popover(el, list);
        const mark = () => [...list.children].forEach((option, i) => option.classList.toggle('is-active', i === active));
        const choose = (index) => {
            ctx.set(row, index);
            pop.close(true);
        };
        mark();
        list.addEventListener('pointermove', (event) => {
            const option = event.target.closest('.option');
            if (option) {
                active = Number(option.dataset.index);
                mark();
            }
        });
        list.addEventListener('click', (event) => {
            const option = event.target.closest('.option');
            if (option) choose(Number(option.dataset.index));
        });
        list.addEventListener('keydown', (event) => {
            if (event.key === 'ArrowDown') active = Math.min(names.length - 1, active + 1);
            else if (event.key === 'ArrowUp') active = Math.max(0, active - 1);
            else if (event.key === 'Home') active = 0;
            else if (event.key === 'End') active = names.length - 1;
            else if (event.key === 'Enter' || event.key === ' ') return void (event.preventDefault(), choose(active));
            else if (event.key === 'Escape' || event.key === 'Tab') return void (event.preventDefault(), event.stopPropagation(), pop.close(true));
            else return;
            event.preventDefault();
            mark();
        });
        list.focus();
    };
    el.addEventListener('click', () => (el.getAttribute('aria-expanded') === 'true' ? closePopover() : open()));
    el.addEventListener('keydown', (event) => {
        if (event.key === 'ArrowDown' || event.key === 'ArrowUp') {
            event.preventDefault();
            open();
        }
    });
    return {
        el,
        update(disabled) {
            const names = items();
            label.textContent = names[clamp(ctx.get(row) ?? 0, 0, names.length - 1)] ?? '';
            el.disabled = disabled;
        },
    };
}

// Farbfeld: runde Fläche, darunter eine Palette und ein Hex-Feld.
export function colorControl(ctx, row, path = row.path) {
    const target = { ...row, path };
    const el = h('button', { class: 'swatch', type: 'button', 'aria-haspopup': 'dialog', 'aria-expanded': 'false', 'aria-label': `${t(row.label)} – ${t('Color')}` });
    el.addEventListener('click', () => {
        if (el.getAttribute('aria-expanded') === 'true') return closePopover();
        const hex = h('input', { class: 'hex', type: 'text', maxlength: '7', spellcheck: 'false', 'aria-label': 'Hex', value: ctx.get(target) });
        const palette = h('div', { class: 'palette' }, SWATCHES.map((color) => h('button', { type: 'button', style: `--c:${color}`, 'aria-label': color, 'aria-pressed': String(color === ctx.get(target)),
            onclick: () => {
                ctx.set(target, color);
                pop.close(true);
            } })));
        const pop = popover(el, h('div', { class: 'color-pop' }, palette, hex), { width: 196 });
        hex.addEventListener('keydown', (event) => {
            if (event.key === 'Enter' && /^#[0-9a-f]{6}$/i.test(hex.value)) {
                ctx.set(target, hex.value.toUpperCase());
                pop.close(true);
            } else if (event.key === 'Escape') {
                event.stopPropagation();
                pop.close(true);
            }
        });
        palette.querySelector('[aria-pressed="true"]')?.focus();
    });
    return {
        el,
        update(disabled) {
            el.style.setProperty('--c', ctx.get(target));
            el.disabled = disabled;
        },
    };
}

const MOUSE = { 1: 'Mouse3', 3: 'Mouse4', 4: 'Mouse5' };
export const keyName = (event) => {
    if (event.key === ' ') return 'Space';
    if (event.key.length === 1) return event.key.toUpperCase();
    return { Control: 'Ctrl', ArrowUp: 'Up', ArrowDown: 'Down', ArrowLeft: 'Left', ArrowRight: 'Right' }[event.key] ?? event.key;
};

// Anzeige einer Taste: auf Deutsch so, wie sie auf deutschen Tastaturen beschriftet ist. Gespeichert wird der Name.
const GERMAN_KEYS = { Insert: 'Einfg', Delete: 'Entf', Home: 'Pos1', End: 'Ende', PageUp: 'Bild↑', PageDown: 'Bild↓', Space: 'Leertaste', Ctrl: 'Strg', Pause: 'Pause', ScrollLock: 'Rollen' };
export const keyLabel = (name) => (currentLanguage() === 'de' ? GERMAN_KEYS[name] ?? name : name) ?? '';

let capturing = null;
export const isCapturing = () => capturing !== null;

// Tastenbelegung: Klick, dann die gewünschte Taste. Esc bricht ab.
export function keyControl(ctx, row) {
    const el = h('button', { class: 'keybind', type: 'button', 'aria-label': t(row.label) });
    const stop = () => {
        if (capturing !== el) return;
        capturing = null;
        delete el.dataset.capturing;
        window.removeEventListener('keydown', onKey, true);
        window.removeEventListener('pointerdown', onPointer, true);
        api.update(false);
    };
    const onKey = (event) => {
        event.preventDefault();
        event.stopPropagation();
        if (['Shift', 'Control', 'Alt', 'Meta'].includes(event.key)) return;
        if (event.key !== 'Escape') ctx.set(row, keyName(event));
        stop();
    };
    const onPointer = (event) => {
        if (MOUSE[event.button]) {
            event.preventDefault();
            event.stopPropagation();
            ctx.set(row, MOUSE[event.button]);
        }
        if (event.target !== el || MOUSE[event.button]) stop();
    };
    el.addEventListener('click', () => {
        if (capturing === el) return stop();
        capturing = el;
        el.dataset.capturing = 'true';
        el.textContent = t('PressKey');
        window.addEventListener('keydown', onKey, true);
        window.addEventListener('pointerdown', onPointer, true);
    });
    const api = {
        el,
        update(disabled) {
            if (capturing !== el) el.textContent = keyLabel(ctx.get(row));
            el.disabled = disabled;
        },
    };
    return api;
}

export function textControl(ctx, row) {
    const el = h('input', { class: 'text', type: 'text', maxlength: row.maxLength ?? 64, placeholder: row.placeholder ? t(row.placeholder) : '', 'aria-label': t(row.label), spellcheck: 'false', autocomplete: 'off' });
    el.addEventListener('input', () => ctx.set(row, el.value));
    return {
        el,
        update(disabled) {
            if (document.activeElement !== el) el.value = ctx.get(row) ?? '';
            el.disabled = disabled;
        },
    };
}

// Mehrfachauswahl als Chips über einem Wahrheits-Array.
export function chipsControl(ctx, row) {
    const buttons = row.items.map((item, i) => {
        const count = row.counts ? h('span', { class: 'chip-count' }) : null;
        const button = h('button', { class: 'chip', type: 'button', 'aria-pressed': 'false', onclick: () => {
            const next = [...ctx.get(row)];
            next[i] = !next[i];
            ctx.set(row, next);
        } }, h('span', { class: 'chip-dot' }), t(item), count);
        return { button, count };
    });
    return {
        el: h('div', { class: 'chips', role: 'group', 'aria-label': t(row.label) }, buttons.map((b) => b.button)),
        update(disabled) {
            const values = ctx.get(row) ?? [];
            const counts = row.counts ? ctx.source('lootCounts') : null;
            buttons.forEach(({ button, count }, i) => {
                button.setAttribute('aria-pressed', String(Boolean(values[i])));
                button.disabled = disabled;
                if (count) count.textContent = String(counts[i] ?? 0);
            });
        },
    };
}

// Hauptschalter über ein Wahrheits-Array: an, aus oder gemischt.
export function masterControl(ctx, row) {
    const el = h('button', { class: 'toggle', type: 'button', role: 'switch', 'aria-label': t(row.label) }, h('span', { class: 'toggle-thumb' }));
    el.addEventListener('click', () => {
        const values = ctx.get(row);
        ctx.set(row, values.map(() => !values.every(Boolean)));
    });
    return {
        el,
        update() {
            const values = ctx.get(row) ?? [];
            const all = values.every(Boolean), none = !values.some(Boolean);
            el.setAttribute('aria-checked', all ? 'true' : none ? 'false' : 'mixed');
        },
    };
}

export function segmentsControl(ctx, row) {
    const buttons = row.values.map((value) => h('button', { class: 'segment', type: 'button', role: 'radio', onclick: () => ctx.set(row, value) }, String(value)));
    const el = h('div', { class: 'segments', role: 'radiogroup', 'aria-label': t(row.label) }, buttons);
    el.addEventListener('keydown', (event) => {
        const index = row.values.indexOf(ctx.get(row));
        const next = event.key === 'ArrowRight' ? index + 1 : event.key === 'ArrowLeft' ? index - 1 : -1;
        if (next < 0 || next >= row.values.length) return;
        event.preventDefault();
        ctx.set(row, row.values[next]);
        buttons[next].focus();
    });
    return {
        el,
        update() {
            const current = ctx.get(row);
            buttons.forEach((button, i) => {
                const on = row.values[i] === current;
                button.setAttribute('aria-checked', String(on));
                button.tabIndex = on ? 0 : -1;
            });
        },
    };
}

// Akzentfarbe: acht Presets und eine eigene Farbe.
export function accentControl(ctx, row) {
    const presets = ACCENT_PRESETS.map((preset) => h('button', { type: 'button', style: `--c:${preset.color}`, title: t(preset.id), 'aria-label': t(preset.id), onclick: () => ctx.set(row, preset.color) }));
    const custom = colorControl(ctx, { ...row, label: 'AccentCustom' });
    custom.el.classList.add('swatch-custom');
    custom.el.title = t('AccentCustom');
    return {
        el: h('div', { class: 'accent' }, h('div', { class: 'accent-presets', role: 'group', 'aria-label': t(row.label) }, presets), custom.el),
        update() {
            const current = String(ctx.get(row)).toUpperCase();
            presets.forEach((button, i) => button.setAttribute('aria-pressed', String(ACCENT_PRESETS[i].color === current)));
            custom.update(false);
        },
    };
}

export function button(label, { iconName, style = 'secondary', onclick, id } = {}) {
    return h('button', { class: `btn btn-${style}`, type: 'button', id, onclick }, iconName ? h('span', { class: 'btn-icon', html: icon(iconName, 16) }) : null, h('span', {}, label));
}
