// Vorschau rechts im Fenster: zeigt, wie sich die Einstellungen des Tabs auswirken. Reine Darstellung mit
// Beispieldaten; gezeichnet wird auf einer Canvas bzw. als kleine Liste. Die Figur-Vorschau (Players, Infected,
// Aim) ist entfernt, bis ein echtes Modell vorliegt.
import { h } from './dom.js';
import { t } from './i18n.js';

const css = (name) => getComputedStyle(document.documentElement).getPropertyValue(name).trim();
const glow = () => Number(css('--glow')) || 0;  // 0..1 aus den Einstellungen; skaliert jeden Schein in der Vorschau
const rgba = (hex, alpha) => {
    const n = parseInt(hex.slice(1), 16);
    return `rgb(${n >> 16} ${(n >> 8) & 255} ${n & 255} / ${alpha})`;
};

function fitCanvas(canvas) {
    const ratio = Math.min(2, devicePixelRatio || 1);
    const { width, height } = canvas.getBoundingClientRect();
    if (canvas.width !== Math.round(width * ratio) || canvas.height !== Math.round(height * ratio)) {
        canvas.width = Math.round(width * ratio);
        canvas.height = Math.round(height * ratio);
    }
    const ctx = canvas.getContext('2d');
    ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
    ctx.clearRect(0, 0, width, height);
    return { ctx, width, height };
}

function label(ctx, text, x, y, color, font = '600 11px Inter, sans-serif', align = 'center') {
    ctx.save();
    ctx.font = font;
    ctx.textAlign = align;
    ctx.textBaseline = 'middle';
    ctx.shadowColor = 'rgb(0 0 0 / 0.9)';
    ctx.shadowBlur = 4;
    ctx.fillStyle = color;
    ctx.fillText(text, x, y);
    ctx.restore();
}

const BLIPS = [
    ['players', 60, -120], ['players', -210, 80], ['players', 320, 260], ['infected', -80, -60], ['infected', 150, 40], ['infected', -30, 190], ['infected', 240, -210],
    ['loot', 90, 130], ['loot', -160, -180], ['loot', -260, 30], ['vehicles', 180, -70], ['vehicles', -120, 280],
];

function drawRadar(canvas, ctx_, time) {
    const { ctx, width, height } = fitCanvas(canvas);
    const radar = ctx_.profile().radar, accent = css('--accent');
    const cx = width / 2, cy = height / 2, radius = Math.min(width, height) * 0.44;
    ctx.save();
    ctx.beginPath();
    ctx.arc(cx, cy, radius, 0, Math.PI * 2);
    ctx.fillStyle = `rgb(8 8 11 / ${0.25 + (radar.background / 100) * 0.7})`;
    ctx.fill();
    ctx.clip();
    const turn = radar.rotate && ctx_.motion() ? time / 9000 : 0;
    ctx.translate(cx, cy);
    ctx.rotate(turn);
    ctx.strokeStyle = 'rgb(255 255 255 / 0.07)';
    for (let i = -6; i <= 6; ++i) {
        ctx.beginPath();
        ctx.moveTo(i * radius / 3, -radius * 2);
        ctx.lineTo(i * radius / 3, radius * 2);
        ctx.moveTo(-radius * 2, i * radius / 3);
        ctx.lineTo(radius * 2, i * radius / 3);
        ctx.stroke();
    }
    const colors = { players: radar.playerColor, infected: radar.infectedColor, loot: radar.lootColor, vehicles: radar.vehicleColor };
    for (const [kind, mx, my] of BLIPS) {
        if (!radar[kind]) continue;
        const x = (mx / radar.zoom) * radius, y = (my / radar.zoom) * radius;
        if (Math.hypot(x, y) > radius) continue;
        ctx.fillStyle = colors[kind];
        ctx.shadowColor = colors[kind];
        ctx.shadowBlur = 10 * glow();
        ctx.beginPath();
        if (kind === 'vehicles') ctx.rect(x - 3.5, y - 3.5, 7, 7);
        else ctx.arc(x, y, kind === 'loot' ? 2.5 : 3.5, 0, Math.PI * 2);
        ctx.fill();
    }
    ctx.restore();
    ctx.save();
    ctx.strokeStyle = 'rgb(255 255 255 / 0.12)';
    for (const k of [1, 2 / 3, 1 / 3]) {
        ctx.beginPath();
        ctx.arc(cx, cy, radius * k, 0, Math.PI * 2);
        ctx.stroke();
    }
    if (ctx_.motion()) {
        const sweep = ctx.createConicGradient(time / 1300, cx, cy);
        sweep.addColorStop(0, rgba(accent, 0));
        sweep.addColorStop(0.92, rgba(accent, 0));
        sweep.addColorStop(1, rgba(accent, 0.18));
        ctx.fillStyle = sweep;
        ctx.beginPath();
        ctx.arc(cx, cy, radius, 0, Math.PI * 2);
        ctx.fill();
    }
    ctx.strokeStyle = rgba(accent, 0.7);
    ctx.shadowColor = accent;
    ctx.shadowBlur = 14 * glow();
    ctx.lineWidth = 1.5;
    ctx.beginPath();
    ctx.arc(cx, cy, radius, 0, Math.PI * 2);
    ctx.stroke();
    ctx.fillStyle = '#ECEDF2';
    ctx.beginPath();
    ctx.moveTo(cx, cy - 7);
    ctx.lineTo(cx + 5, cy + 5);
    ctx.lineTo(cx - 5, cy + 5);
    ctx.closePath();
    ctx.fill();
    ctx.restore();
    label(ctx, 'N', cx + Math.sin(turn) * (radius - 12), cy - Math.cos(turn) * (radius - 12), '#ECEDF2', '700 11px Rajdhani, sans-serif');
    label(ctx, `${radar.zoom} m`, cx, cy + radius + 14, css('--muted'), '500 10px "JetBrains Mono", monospace');
}

const kv = (key, value, tone = '') => h('div', { class: 'kv' }, h('span', {}, key), h('span', { class: `kv-value ${tone}` }, value));

export function createPreview(kind, deps) {
    let frame = 0, alive = true;
    const titles = { radar: 'CardRadarPreview', scene: 'CardScene', slot: 'CardSlotDetails' };
    const body = h('div', { class: 'preview-body' });
    const el = h('aside', { class: 'preview card', dataset: { card: 'preview' } }, h('div', { class: 'card-head' }, h('span', { class: 'card-title' }, t(titles[kind]))), body);
    const canvas = kind === 'radar' ? h('canvas', { class: 'preview-canvas' }) : null;
    if (canvas) body.append(canvas);
    const animated = kind === 'radar';

    const draw = (time) => {
        if (body.isConnected) drawRadar(canvas, deps, time);
    };
    // Mit Bewegung läuft die Schleife durch; sonst wird nur bei einer Änderung neu gezeichnet.
    const loop = (time) => {
        if (!alive) return;
        draw(time);
        frame = deps.motion() && deps.visible() ? requestAnimationFrame(loop) : 0;
    };

    const list = () => {
        body.replaceChildren();
        const profile = deps.profile();
        if (kind === 'scene') {
            const w = profile.world;
            const hours = Math.floor(w.timeOfDay), minutes = Math.round((w.timeOfDay - hours) * 60);
            body.append(h('div', { class: 'sky', style: `--day:${Math.max(0, Math.sin(((w.timeOfDay - 6) / 12) * Math.PI))};--fog:${w.fog / 100}` }, h('span', { class: 'sun' })),
                kv(t('TimeOfDay'), `${String(hours).padStart(2, '0')}:${String(minutes).padStart(2, '0')}`), kv(t('Weather'), t(['WeatherClear', 'WeatherCloudy', 'WeatherRain', 'WeatherStorm'][w.weather])),
                kv(t('Fog'), `${w.fog} %`), kv(t('ViewDistance'), `${w.viewDistance} m`), kv(t('Fov'), `${w.fov}°`), kv(t('Freecam'), t(w.freecam ? 'Yes' : 'No')));
        } else if (kind === 'slot') {
            const slot = deps.slot();
            if (!slot) return void body.append(h('p', { class: 'empty' }, t('SlotNone')));
            body.append(kv(t('ColName'), slot.name), kv(t('ColModified'), slot.modified), kv(t('ColSize'), slot.size), kv(t('ColSchema'), `v${slot.schema}`),
                kv(t('ColStatus'), t(slot.status), slot.status === 'SlotValid' ? 'ok' : 'warn'), kv(t('SlotLoaded'), t(slot.name === deps.activeSlot() ? 'Yes' : 'No')),
                h('div', { class: 'kv-head' }, t('CardContents')), kv(t('Distance'), `${profile.distance} m`), kv(t('SlotPlayerBoxes'), t(profile.players.boxes ? 'Yes' : 'No')),
                kv(t('SlotInfectedBoxes'), t(profile.infected.boxes ? 'Yes' : 'No')), kv(t('SlotLootCategories'), `${profile.loot.categories.filter(Boolean).length} / ${profile.loot.categories.length}`));
        }
    };

    return {
        el,
        update() {
            if (animated) {
                if (!frame) frame = requestAnimationFrame(loop);
            } else list();
        },
        destroy() {
            alive = false;
            cancelAnimationFrame(frame);
        },
    };
}
