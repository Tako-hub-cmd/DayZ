// Vorschau rechts im Fenster: zeigt, wie sich die Einstellungen des Tabs auswirken. Reine Darstellung mit
// Beispieldaten; gezeichnet wird auf einer Canvas bzw. als kleine Liste.
import { h } from './dom.js';
import { BONES, DEFAULT_FIGURE, loadGlb } from './glb.js';
import { t } from './i18n.js';
import { createScene } from './scene3d.js';

const TARGET_DISTANCE = 184;
const AIM_BONES = ['head', 'neck', 'chest', 'hips'];

const css = (name) => getComputedStyle(document.documentElement).getPropertyValue(name).trim();
const glow = () => Number(css('--glow')) || 0;  // 0..1 aus den Einstellungen; skaliert jeden Schein in der Vorschau
const rgba = (hex, alpha) => {
    const n = parseInt(hex.slice(1), 16);
    return `rgb(${n >> 16} ${(n >> 8) & 255} ${n & 255} / ${alpha})`;
};
const unit = (hex) => {
    const n = parseInt(hex.slice(1), 16);
    return [(n >> 16) / 255, ((n >> 8) & 255) / 255, (n & 255) / 255];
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

// Eine Bühne für alle Tabs: WebGL-Fläche für ein Modell (falls eines geladen ist), darüber eine 2D-Fläche für
// Knochenfigur, Box, Skelett und Beschriftung. Sie wird einmal je Modell angelegt und in die jeweils sichtbare
// Vorschau umgehängt (WebGL-Kontexte sind begrenzt).
//
// Ohne Modell zeigt die Vorschau die Standardfigur aus Knochen. Für ein echtes Modell nennt der Host die Datei
// (system.model, eine .glb unter assets/models); ihre Gelenke kommen aus den Knoten des Modells.
let stage = null;

export const modelLoaded = () => Boolean(stage?.scene?.hasMesh);

function getStage(deps) {
    const url = deps.modelUrl();
    if (stage?.url === url) return stage;
    const gl = h('canvas', { class: 'stage-gl' }), fx = h('canvas', { class: 'stage-fx' });
    const el = h('div', { class: 'preview-stage', title: t('ViewportHint') }, h('div', { class: 'stage-floor' }), gl, fx);
    const created = { url, el, gl, fx, figure: DEFAULT_FIGURE, scene: createScene(gl, DEFAULT_FIGURE), yaw: 0.45, dragging: false, failed: false };
    stage = created;
    if (url) {
        created.scene = null;  // bis das Modell da ist, bleibt die Fläche leer
        loadGlb(url).then((model) => {
            created.figure = model;
            created.scene = createScene(gl, model);
            created.failed = created.scene === null;
            deps.redraw();
        }).catch(() => {
            created.failed = true;
            deps.redraw();
        });
    }
    let lastX = 0;
    el.addEventListener('pointerdown', (event) => {
        el.setPointerCapture(event.pointerId);
        created.dragging = true;
        lastX = event.clientX;
        deps.redraw();
    });
    el.addEventListener('pointermove', (event) => {
        if (!created.dragging) return;
        created.yaw += (event.clientX - lastX) * 0.012;
        lastX = event.clientX;
        deps.redraw();
    });
    const release = () => (created.dragging = false);
    el.addEventListener('pointerup', release);
    el.addEventListener('pointercancel', release);
    return created;
}

// Breite der Knochen in Metern; alles Übrige ist ein dünner Verbinder.
const BONE_WIDTH = { 'hips>chest': 0.2, 'chest>neck': 0.1, 'neck>head': 0.08, 'l_hip>l_knee': 0.12, 'r_hip>r_knee': 0.12, 'l_knee>l_foot': 0.09, 'r_knee>r_foot': 0.09,
    'l_shoulder>l_elbow': 0.085, 'r_shoulder>r_elbow': 0.085, 'l_elbow>l_hand': 0.07, 'r_elbow>r_hand': 0.07 };

// Die Figur selbst: jeder Knochen als weiche Kapsel, Gelenke als Punkte, der Kopf als Kreis. Sie steht für den
// Körper, solange kein Modell geladen ist.
function drawBones(ctx, at, metre, dim) {
    ctx.save();
    ctx.lineCap = 'round';
    ctx.globalAlpha = dim;
    for (const [from, to] of BONES) {
        ctx.strokeStyle = 'rgb(255 255 255 / 0.11)';
        ctx.lineWidth = Math.max(2, (BONE_WIDTH[`${from}>${to}`] ?? 0.05) * metre);
        ctx.beginPath();
        ctx.moveTo(...at(from));
        ctx.lineTo(...at(to));
        ctx.stroke();
    }
    const [hx, hy] = at('head');
    ctx.fillStyle = 'rgb(255 255 255 / 0.11)';
    ctx.strokeStyle = 'rgb(255 255 255 / 0.32)';
    ctx.lineWidth = 1.25;
    ctx.beginPath();
    ctx.arc(hx, hy, 0.105 * metre, 0, Math.PI * 2);
    ctx.fill();
    ctx.stroke();
    ctx.fillStyle = 'rgb(255 255 255 / 0.5)';
    for (const name of Object.keys(DEFAULT_FIGURE.joints)) {
        if (name === 'head') continue;
        const [x, y] = at(name);
        ctx.beginPath();
        ctx.arc(x, y, 2.2, 0, Math.PI * 2);
        ctx.fill();
    }
    ctx.restore();
}

function espBox(ctx, r, style) {
    const { corner, lineWidth, filled, fillOpacity, color } = style;
    ctx.save();
    ctx.strokeStyle = color;
    ctx.lineWidth = lineWidth;
    ctx.shadowColor = rgba(color, 0.6);
    ctx.shadowBlur = 14 * glow();
    if (filled) {
        ctx.fillStyle = rgba(color, fillOpacity / 100);
        ctx.beginPath();
        ctx.roundRect(r.x, r.y, r.w, r.h, corner === 1 ? 10 : 0);
        ctx.fill();
    }
    ctx.beginPath();
    if (corner === 2) {
        const n = Math.min(r.w, r.h) * 0.2;
        for (const [x, y, dx, dy] of [[r.x, r.y, 1, 1], [r.x + r.w, r.y, -1, 1], [r.x + r.w, r.y + r.h, -1, -1], [r.x, r.y + r.h, 1, -1]]) {
            ctx.moveTo(x + dx * n, y);
            ctx.lineTo(x, y);
            ctx.lineTo(x, y + dy * n);
        }
    } else {
        ctx.roundRect(r.x, r.y, r.w, r.h, corner === 1 ? 10 : 0);
    }
    ctx.stroke();
    ctx.restore();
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

function drawModel(deps, time, kind) {
    const { ctx, width, height } = fitCanvas(stage.fx);
    if (stage.failed) return void label(ctx, t('FatalAssets'), width / 2, height / 2, '#FFB347', '500 11px Inter, sans-serif');
    if (!stage.scene) return;
    const accent = css('--accent'), profile = deps.profile();
    const beyond = kind !== 'aim' && profile.distance < TARGET_DISTANCE;
    const yaw = stage.yaw + (deps.motion() && !stage.dragging ? Math.sin(time / 2600) * 0.22 : 0);
    stage.scene.render(yaw, { base: [0.34, 0.34, 0.42], rim: unit(accent).map((v) => v * (0.35 + glow())), dim: beyond ? 0.3 : 1, fill: 0.72, shiftY: 0.015 });
    const at = (name) => stage.scene.project(stage.figure.joints[name]);
    const b = stage.scene.bounds();
    const frame = { x: b.x - 7, y: b.y - 7, w: b.w + 14, h: b.h + 14 };
    if (!stage.scene.hasMesh) {
        const [, top] = at('head'), [, bottom] = at('l_foot');
        drawBones(ctx, at, Math.abs(bottom - top) / (stage.figure.joints.head[1] - stage.figure.joints.l_foot[1]), beyond ? 0.35 : 1);
    }

    if (kind === 'aim') {
        const aim = profile.aim;
        const [bx, by] = at(AIM_BONES[aim.bone] ?? 'head');
        if (aim.drawFov) {
            ctx.save();
            const radius = 16 + (aim.fovRadius / 600) * Math.min(width, height) * 0.42;
            ctx.strokeStyle = rgba(accent, aim.enabled ? 0.95 : 0.45);
            ctx.shadowColor = rgba(accent, 0.8);
            ctx.shadowBlur = aim.enabled ? 18 * glow() : 0;
            ctx.lineWidth = 1.5;
            ctx.setLineDash([7, 5]);
            ctx.lineDashOffset = deps.motion() ? -time / 60 : 0;
            ctx.beginPath();
            ctx.arc(width / 2, height * 0.45, radius, 0, Math.PI * 2);
            ctx.stroke();
            ctx.restore();
        }
        ctx.save();
        ctx.strokeStyle = '#FFB347';
        ctx.shadowColor = 'rgb(255 179 71 / 0.8)';
        ctx.shadowBlur = 12 * glow();
        ctx.lineWidth = 1.75;
        const pulse = deps.motion() ? 1 + Math.sin(time / 260) * 0.12 : 1;
        ctx.beginPath();
        ctx.arc(bx, by, 7 * pulse, 0, Math.PI * 2);
        for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
            ctx.moveTo(bx + dx * 11, by + dy * 11);
            ctx.lineTo(bx + dx * 17, by + dy * 17);
        }
        ctx.stroke();
        ctx.restore();
        label(ctx, t(['BoneHead', 'BoneNeck', 'BoneChest', 'BonePelvis'][aim.bone] ?? 'BoneHead'), bx + 26, by, '#FFB347', '600 11px Inter, sans-serif', 'left');
        return;
    }

    const s = profile[kind];
    ctx.save();
    if (beyond) ctx.globalAlpha = 0.3;
    if (s.snaplines) {
        ctx.save();
        ctx.strokeStyle = s.snapColor;
        ctx.lineWidth = 1.25;
        ctx.beginPath();
        ctx.moveTo(width / 2, height);
        ctx.lineTo(frame.x + frame.w / 2, frame.y + frame.h);
        ctx.stroke();
        ctx.restore();
    }
    if (s.boxes) espBox(ctx, frame, { corner: s.corner, lineWidth: s.lineWidth, filled: s.filled, fillOpacity: s.fillOpacity, color: s.color });
    if (s.skeleton) {
        ctx.save();
        ctx.strokeStyle = ctx.fillStyle = s.skeletonColor;
        ctx.lineWidth = 1.5;
        ctx.lineCap = 'round';
        ctx.beginPath();
        for (const [from, to] of BONES) {
            ctx.moveTo(...at(from));
            ctx.lineTo(...at(to));
        }
        ctx.stroke();
        for (const name of Object.keys(stage.figure.joints)) {
            const [x, y] = at(name);
            ctx.beginPath();
            ctx.arc(x, y, 2, 0, Math.PI * 2);
            ctx.fill();
        }
        ctx.restore();
    }
    if (s.health) {
        const x = frame.x - 9, hp = 0.72;
        ctx.fillStyle = s.healthColor;
        ctx.fillRect(x, frame.y, 4, frame.h);
        ctx.fillStyle = '#3DDC97';
        ctx.fillRect(x, frame.y + frame.h * (1 - hp), 4, frame.h * hp);
    }
    if (s.headDot) {
        const [x, y] = at('head');
        ctx.fillStyle = s.headDotColor;
        ctx.beginPath();
        ctx.arc(x, y, 3.5, 0, Math.PI * 2);
        ctx.fill();
    }
    const cx = frame.x + frame.w / 2;
    if (kind === 'players' && s.name) label(ctx, 'Survivor', cx, frame.y - 13, s.nameColor);
    if (kind === 'infected' && s.typeLabel) label(ctx, 'Runner', cx, frame.y - 13, s.typeColor);
    let below = frame.y + frame.h + 14;
    if (kind === 'players' && s.distanceLabel) {
        label(ctx, `${TARGET_DISTANCE} m`, cx, below, s.distanceColor, '500 11px "JetBrains Mono", monospace');
        below += 15;
    }
    if (kind === 'players' && s.weapon) label(ctx, 'M4-A1', cx, below, s.weaponColor, '500 10px "JetBrains Mono", monospace');
    ctx.restore();
    if (beyond) label(ctx, t('OutOfRange'), width / 2, height * 0.5, '#FFB347', '600 12px Inter, sans-serif');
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
    const titles = { model: 'CardPreview', aim: 'CardAimPreview', radar: 'CardRadarPreview', loot: 'NearestHits', scene: 'CardScene', slot: 'CardSlotDetails' };
    const body = h('div', { class: 'preview-body' });
    const el = h('aside', { class: 'preview card', dataset: { card: 'preview' } }, h('div', { class: 'card-head' }, h('span', { class: 'card-title' }, t(titles[kind]))), body);
    const is3d = kind === 'model' || kind === 'aim';
    const canvas = kind === 'radar' ? h('canvas', { class: 'preview-canvas' }) : null;
    if (canvas) body.append(canvas);
    if (is3d) body.append(getStage(deps).el);
    const animated = is3d || kind === 'radar';

    const draw = (time) => {
        if (!body.isConnected) return;
        if (kind === 'radar') drawRadar(canvas, deps, time);
        else drawModel(deps, time, kind === 'aim' ? 'aim' : deps.tab());
    };
    // Mit Bewegung läuft die Schleife durch; sonst wird nur bei einer Änderung neu gezeichnet.
    const loop = (time) => {
        if (!alive) return;
        draw(time);
        frame = (deps.motion() || stage?.dragging) && deps.visible() ? requestAnimationFrame(loop) : 0;
    };

    const list = () => {
        body.replaceChildren();
        const profile = deps.profile();
        if (kind === 'loot') {
            const { hits, shown } = deps.loot();
            body.append(kv(t('MaxHits'), `${shown.length} / ${hits}`));
            if (shown.length === 0) body.append(h('p', { class: 'empty' }, t('NoLootHits')));
            for (const item of shown.slice(0, 9)) {
                body.append(h('div', { class: 'hit' }, h('span', { class: `tier tier-${item.tier}` }, `T${item.tier}`), h('span', { class: 'hit-name' }, profile.loot.name ? item.name : '—'),
                    profile.loot.showDistance ? h('span', { class: 'hit-dist' }, `${item.distance} m`) : null));
            }
        } else if (kind === 'scene') {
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
