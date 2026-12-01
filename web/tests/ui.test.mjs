// Prüft die Web-Oberfläche in Chromium (dieselbe Engine wie WebView2).
//   node --test web/tests/          Bilder landen in web/tests/shots/
import assert from 'node:assert/strict';
import fs from 'node:fs';
import http from 'node:http';
import { createRequire } from 'node:module';
import path from 'node:path';
import { after, before, test } from 'node:test';
import { fileURLToPath } from 'node:url';

const require = createRequire(import.meta.url);
const { chromium } = require('playwright');

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
const shots = path.join(root, 'web/tests/shots');
const types = { '.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.json': 'application/json', '.svg': 'image/svg+xml',
    '.ttf': 'font/ttf', '.otf': 'font/otf', '.png': 'image/png', '.glb': 'model/gltf-binary' };

let server, browser, base;
const errors = [];

before(async () => {
    fs.mkdirSync(shots, { recursive: true });
    server = http.createServer((req, res) => {
        const file = path.join(root, decodeURIComponent(new URL(req.url, 'http://x').pathname));
        if (!file.startsWith(root) || !fs.existsSync(file) || fs.statSync(file).isDirectory()) {
            res.writeHead(404).end();
            return;
        }
        res.writeHead(200, { 'content-type': types[path.extname(file)] ?? 'application/octet-stream' }).end(fs.readFileSync(file));
    });
    await new Promise((ok) => server.listen(0, '127.0.0.1', ok));
    base = `http://127.0.0.1:${server.address().port}/web/index.html`;
    browser = await chromium.launch();
});

after(async () => {
    await browser?.close();
    server?.close();
});

async function open(options = {}) {
    const page = await browser.newPage({ viewport: { width: 1920, height: 1080 }, deviceScaleFactor: 1, ...options });
    page.on('pageerror', (e) => errors.push(String(e)));
    page.on('console', (m) => m.type() === 'error' && errors.push(m.text()));
    await page.goto(base);
    await page.waitForFunction(() => window.nexus?.ready === true);
    await page.evaluate(() => document.fonts.ready);
    return page;
}
const settle = (page, ms = 450) => page.waitForTimeout(ms);
const box = async (page, selector) => (await page.locator(selector).boundingBox());
const TABS = ['players', 'infected', 'loot', 'world', 'aim', 'radar', 'misc', 'config'];

test('lädt ohne Fehler und kennt alle Texte', async () => {
    const page = await open();
    await settle(page);
    for (const tab of TABS) {
        await page.click(`#tabs [data-tab="${tab}"]`);
        await settle(page, 120);
    }
    assert.deepEqual(errors, []);
    assert.deepEqual(await page.evaluate(() => window.nexus.missingStrings()), []);
    await page.close();
});

test('Kopfleiste ist oben am Bildschirm angedockt und volle Breite', async () => {
    const page = await open();
    const b = await box(page, '#topbar');
    assert.equal(b.x, 0);
    assert.equal(b.y, 0);
    assert.equal(b.width, 1920);
    assert.ok(b.height >= 52 && b.height <= 68, `Höhe ${b.height}`);
    assert.equal(await page.locator('#tabs [role="tab"]').count(), 8);
    assert.ok(await page.locator('#topbar .logo svg').isVisible());
    await page.close();
});

test('Tab-Fenster steht mittig und ist 2/5 kleiner als die frühere Karte', async () => {
    const page = await open();
    await settle(page);
    const b = await box(page, '#win');
    const top = await box(page, '#topbar');
    // Frühere Karte bei 1920 x 1080: 1872 x 976. 60 % davon: 1123 x 586.
    assert.ok(Math.abs(b.width - 1123) <= 12, `Breite ${b.width}`);
    assert.ok(Math.abs(b.height - 586) <= 40, `Höhe ${b.height}`);
    assert.ok(Math.abs(b.x + b.width / 2 - 960) <= 1, 'waagerecht mittig');
    const free = 1080 - top.height;
    assert.ok(Math.abs(b.y + b.height / 2 - (top.height + free / 2)) <= 1, 'senkrecht mittig unter der Kopfleiste');
    await page.close();
});

test('Fenster lässt sich an der Titelleiste verschieben, bleibt im Bild, Doppelklick zentriert', async () => {
    const page = await open();
    await settle(page);
    const start = await box(page, '#win');
    const grip = await box(page, '#win .win-title');
    await page.mouse.move(grip.x + 200, grip.y + grip.height / 2);
    await page.mouse.down();
    await page.mouse.move(grip.x + 200 - 300, grip.y + grip.height / 2 + 120, { steps: 6 });
    await page.mouse.up();
    let b = await box(page, '#win');
    assert.ok(Math.abs(b.x - (start.x - 300)) <= 1 && Math.abs(b.y - (start.y + 120)) <= 1, `verschoben auf ${b.x},${b.y}`);
    assert.equal(b.width, start.width);
    const moved = await page.evaluate(() => window.nexus.sent.filter((m) => m.type === 'window').at(-1));
    assert.ok(moved && Math.abs(moved.x - b.x) <= 1 && Math.abs(moved.y - b.y) <= 1, 'Position wird dem Host gemeldet');

    // Weit hinaus ziehen: Titelleiste bleibt erreichbar, Fenster rutscht nicht unter die Kopfleiste.
    const g2 = await box(page, '#win .win-title');
    await page.mouse.move(g2.x + 200, g2.y + 10);
    await page.mouse.down();
    await page.mouse.move(-2000, -2000, { steps: 4 });
    await page.mouse.up();
    b = await box(page, '#win');
    const top = await box(page, '#topbar');
    assert.ok(b.y >= top.height, `oben begrenzt (${b.y})`);
    assert.ok(b.x + b.width >= 120, 'links bleibt ein Rest sichtbar');

    // Sichtbar ist nur noch der rechte Rand der Titelleiste; dort (links neben den Knöpfen) doppelklicken.
    await page.mouse.dblclick(b.x + b.width - 100, b.y + 20);
    await settle(page);
    b = await box(page, '#win');
    assert.ok(Math.abs(b.x - start.x) <= 1 && Math.abs(b.y - start.y) <= 1, 'Doppelklick zentriert');
    await page.close();
});

test('Einfg blendet das Overlay aus und wieder ein', async () => {
    const page = await open();
    await settle(page);
    assert.equal(await page.evaluate(() => document.getElementById('overlay').classList.contains('is-hidden')), false);
    await page.keyboard.press('Insert');
    await settle(page);
    assert.equal(await page.evaluate(() => document.getElementById('overlay').classList.contains('is-hidden')), true);
    await page.waitForFunction(() => ['topbar', 'win'].every((id) => getComputedStyle(document.getElementById(id)).visibility === 'hidden'), null, { timeout: 2000 });
    assert.deepEqual(await page.evaluate(() => window.nexus.sent.filter((m) => m.type === 'visible').at(-1)), { type: 'visible', value: false });
    await page.keyboard.press('Insert');
    await settle(page);
    assert.equal(await page.evaluate(() => document.getElementById('overlay').classList.contains('is-hidden')), false);
    assert.ok(await page.locator('#win').isVisible());
    // Der Host kann ebenfalls schalten (globaler Hotkey).
    await page.evaluate(() => window.nexus.receive({ type: 'visible', value: false }));
    assert.equal(await page.evaluate(() => document.getElementById('overlay').classList.contains('is-hidden')), true);
    await page.close();
});

test('Tabs: Klick, F6/F4 und Inhalt je Tab', async () => {
    const page = await open();
    await settle(page);
    assert.equal(await page.getAttribute('#tabs [data-tab="players"]', 'aria-selected'), 'true');
    await page.click('#tabs [data-tab="aim"]');
    assert.equal(await page.getAttribute('#tabs [data-tab="aim"]', 'aria-selected'), 'true');
    assert.ok(await page.locator('[data-row="aim.fovRadius"]').isVisible());
    await page.click('#win .win-title', { position: { x: 300, y: 10 } });
    await page.keyboard.press('F6');
    assert.equal(await page.getAttribute('#tabs [data-tab="radar"]', 'aria-selected'), 'true');
    await page.keyboard.press('F4');
    await page.keyboard.press('F4');
    assert.equal(await page.getAttribute('#tabs [data-tab="world"]', 'aria-selected'), 'true');
    const expected = { players: 17, infected: 12, loot: 11, world: 13, aim: 19, radar: 9, misc: 22, config: 1 };
    for (const tab of TABS) {
        await page.click(`#tabs [data-tab="${tab}"]`);
        await settle(page, 80);
        const rows = await page.locator('#win [data-row]').count();
        assert.ok(rows >= expected[tab], `${tab}: ${rows} Zeilen, erwartet mindestens ${expected[tab]}`);
    }
    await page.close();
});

test('Inhalt ragt nie aus dem Fenster, keine waagerechte Bildlaufleiste', async () => {
    const page = await open();
    for (const tab of TABS) {
        await page.click(`#tabs [data-tab="${tab}"]`);
        await settle(page, 350);
        const result = await page.evaluate(() => {
            const win = document.getElementById('win').getBoundingClientRect();
            const out = [];
            for (const el of document.querySelectorAll('#win .card')) {
                const r = el.getBoundingClientRect();
                if (r.left < win.left - 0.5 || r.right > win.right + 0.5) out.push(el.dataset.card ?? 'card');
            }
            const body = document.querySelector('#win .win-body');
            return { out, overflowX: body.scrollWidth > body.clientWidth + 1, pageX: document.documentElement.scrollWidth > innerWidth };
        });
        assert.deepEqual(result, { out: [], overflowX: false, pageX: false }, tab);
    }
    await page.close();
});

test('Schalter: Klick und Tastatur ändern den Wert und melden ihn dem Host', async () => {
    const page = await open();
    await settle(page);
    const row = '[data-row="players.boxes"] [role="switch"]';
    assert.equal(await page.getAttribute(row, 'aria-checked'), 'true');
    await page.click(row);
    assert.equal(await page.getAttribute(row, 'aria-checked'), 'false');
    assert.equal(await page.evaluate(() => window.nexus.store.get('profile', 'players.boxes')), false);
    assert.deepEqual(await page.evaluate(() => window.nexus.sent.at(-1)), { type: 'set', store: 'profile', path: 'players.boxes', value: false });
    assert.equal(await page.evaluate(() => document.querySelector('#win .win-title .dirty').hidden), false, 'Ungespeichert-Marke nach einer Änderung');
    // Abhängige Unteroptionen sind gesperrt und nicht per Tab erreichbar.
    assert.equal(await page.getAttribute('[data-row="players.filled"]', 'aria-disabled'), 'true');
    assert.equal(await page.locator('[data-row="players.filled"] [role="switch"]').isDisabled(), true);
    await page.focus(row);
    await page.keyboard.press('Space');
    assert.equal(await page.getAttribute(row, 'aria-checked'), 'true');
    assert.equal(await page.getAttribute('[data-row="players.filled"]', 'aria-disabled'), 'false');
    await page.keyboard.press('ArrowLeft');
    assert.equal(await page.getAttribute(row, 'aria-checked'), 'false');
    await page.keyboard.press('ArrowRight');
    assert.equal(await page.getAttribute(row, 'aria-checked'), 'true');
    assert.equal(await page.evaluate(() => document.querySelector('#win .win-title .dirty').hidden), true, 'zurück auf dem gespeicherten Stand: keine Marke');
    await page.close();
});

test('Regler: Tastatur, Ziehen mit Wert-Blase, Zahlenfeld', async () => {
    const page = await open();
    await settle(page);
    const slider = '#topbar [data-row="distance"] [role="slider"]';
    assert.equal(await page.getAttribute(slider, 'aria-valuenow'), '350');
    await page.focus(slider);
    await page.keyboard.press('ArrowRight');
    assert.equal(await page.evaluate(() => window.nexus.store.get('profile', 'distance')), 360);
    await page.keyboard.press('End');
    assert.equal(await page.evaluate(() => window.nexus.store.get('profile', 'distance')), 1200);
    await page.keyboard.press('Home');
    assert.equal(await page.evaluate(() => window.nexus.store.get('profile', 'distance')), 50);

    await page.click('#tabs [data-tab="aim"]');
    await settle(page);
    const fov = '[data-row="aim.fovRadius"] [role="slider"]';
    const track = await box(page, fov);
    await page.mouse.move(track.x + 4, track.y + track.height / 2);
    await page.mouse.down();
    await page.mouse.move(track.x + track.width / 2, track.y + track.height / 2, { steps: 4 });
    assert.ok(await page.locator('[data-row="aim.fovRadius"] .slider-bubble').isVisible(), 'Wert-Blase beim Ziehen');
    await page.mouse.up();
    const value = await page.evaluate(() => window.nexus.store.get('profile', 'aim.fovRadius'));
    assert.ok(Math.abs(value - 310) <= 20 && value % 10 === 0, `Mitte der Spur ergibt etwa 310, ist ${value}`);

    const field = '[data-row="aim.fovRadius"] input.num';
    await page.fill(field, '9999');
    await page.keyboard.press('Enter');
    assert.equal(await page.evaluate(() => window.nexus.store.get('profile', 'aim.fovRadius')), 600, 'auf die Grenze gesetzt');
    await page.fill(field, 'abc');
    await page.keyboard.press('Enter');
    assert.equal(await page.inputValue(field), '600', 'ungültige Eingabe wird verworfen');
    await page.close();
});

test('Dropdown, Tastenbelegung und Farbfeld', async () => {
    const page = await open();
    await page.click('#tabs [data-tab="aim"]');
    await settle(page);
    await page.focus('[data-row="aim.bone"] .dropdown');
    await page.keyboard.press('Enter');
    assert.ok(await page.locator('.popover [role="option"]').first().isVisible());
    await page.keyboard.press('ArrowDown');
    await page.keyboard.press('ArrowDown');
    await page.keyboard.press('Enter');
    assert.equal(await page.evaluate(() => window.nexus.store.get('profile', 'aim.bone')), 2);
    assert.equal(await page.locator('.popover').count(), 0);
    await page.keyboard.press('Enter');
    await page.keyboard.press('Escape');
    assert.equal(await page.locator('.popover').count(), 0, 'Esc schließt die Liste');
    assert.equal(await page.evaluate(() => document.getElementById('overlay').classList.contains('is-hidden')), false);

    const key = '[data-row="aim.key"] .keybind';
    await page.click(key);
    assert.equal(await page.getAttribute(key, 'data-capturing'), 'true');
    await page.keyboard.press('F6');  // wird belegt, wechselt nicht den Tab
    assert.equal(await page.evaluate(() => window.nexus.store.get('profile', 'aim.key')), 'F6');
    assert.equal(await page.getAttribute('#tabs [data-tab="aim"]', 'aria-selected'), 'true');
    await page.click(key);
    await page.keyboard.press('Escape');
    assert.equal(await page.evaluate(() => window.nexus.store.get('profile', 'aim.key')), 'F6', 'Esc bricht ab');

    await page.click('#tabs [data-tab="players"]');
    await settle(page);
    await page.click('[data-row="players.skeleton"] .swatch');
    await page.click('.popover .palette button >> nth=2');
    const color = await page.evaluate(() => window.nexus.store.get('profile', 'players.skeletonColor'));
    assert.match(color, /^#[0-9A-F]{6}$/);
    assert.notEqual(color, '#ECEDF2');
    await page.close();
});

test('Suche springt zur Einstellung und markiert sie', async () => {
    const page = await open();
    await settle(page);
    await page.keyboard.press('Control+K');
    assert.equal(await page.evaluate(() => document.activeElement.id), 'search');
    await page.keyboard.type('nebel');
    assert.ok(await page.locator('.search-results [role="option"]').first().isVisible());
    await page.keyboard.press('Enter');
    await settle(page);
    assert.equal(await page.getAttribute('#tabs [data-tab="world"]', 'aria-selected'), 'true');
    assert.ok(await page.locator('[data-row="world.fog"].is-marked').isVisible());
    assert.equal(await page.inputValue('#search'), '');
    await page.close();
});

test('Akzentfarbe: Presets setzen die Farbe, Schrift darauf bleibt lesbar', async () => {
    const page = await open();
    await page.click('#tabs [data-tab="misc"]');
    await settle(page);
    const presets = await page.locator('[data-row="accentColor"] .accent-presets button').count();
    assert.equal(presets, 8);
    const result = await page.evaluate(async () => {
        const lum = (hex) => {
            const c = [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16) / 255).map((u) => (u <= 0.03928 ? u / 12.92 : ((u + 0.055) / 1.055) ** 2.4));
            return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
        };
        const contrast = (a, b) => (Math.max(lum(a), lum(b)) + 0.05) / (Math.min(lum(a), lum(b)) + 0.05);
        const out = [];
        for (const button of document.querySelectorAll('[data-row="accentColor"] .accent-presets button')) {
            button.click();
            const style = getComputedStyle(document.documentElement);
            const accent = style.getPropertyValue('--accent').trim(), on = style.getPropertyValue('--on-accent').trim();
            out.push({ accent, pref: window.nexus.store.get('prefs', 'accentColor'), ok: contrast(accent, on) >= 4.5 });
        }
        return out;
    });
    assert.equal(new Set(result.map((r) => r.accent)).size, 8);
    for (const r of result) {
        assert.equal(r.accent.toUpperCase(), r.pref.toUpperCase());
        assert.ok(r.ok, `Kontrast auf ${r.accent}`);
    }
    await page.close();
});

test('Bewegung reduzieren und Partikel-Schalter halten die Partikel an', async () => {
    const page = await open();
    await settle(page, 1500);
    assert.ok(await page.evaluate(() => window.nexus.particles.alive()) > 0, 'Glut läuft');
    await page.evaluate(() => window.nexus.store.set('prefs', 'reduceMotion', true));
    await settle(page, 200);
    assert.equal(await page.evaluate(() => window.nexus.particles.alive()), 0);
    assert.equal(await page.evaluate(() => document.documentElement.classList.contains('reduce-motion')), true);
    await page.evaluate(() => { window.nexus.store.set('prefs', 'reduceMotion', false); window.nexus.store.set('prefs', 'particles', false); });
    await settle(page, 200);
    assert.equal(await page.evaluate(() => window.nexus.particles.alive()), 0);
    await page.close();
});

test('Sprache umschalten übersetzt die Oberfläche', async () => {
    const page = await open();
    await settle(page);
    assert.equal((await page.textContent('#tabs [data-tab="players"] .tab-label')).trim(), 'Spieler');
    await page.evaluate(() => window.nexus.store.set('prefs', 'language', 1));
    await settle(page, 150);
    assert.equal((await page.textContent('#tabs [data-tab="players"] .tab-label')).trim(), 'Players');
    await page.close();
});

test('Host-Nachricht "init" ersetzt Profil und Einstellungen', async () => {
    const page = await open();
    await settle(page);
    await page.evaluate(() => {
        const profile = structuredClone(window.nexus.store.snapshot('profile'));
        profile.distance = 800;
        profile.players.boxes = false;
        window.nexus.receive({ type: 'init', profile, prefs: { ...window.nexus.store.snapshot('prefs'), accentColor: '#00E5FF' } });
    });
    await settle(page, 150);
    assert.equal(await page.getAttribute('#topbar [data-row="distance"] [role="slider"]', 'aria-valuenow'), '800');
    assert.equal(await page.getAttribute('[data-row="players.boxes"] [role="switch"]', 'aria-checked'), 'false');
    assert.equal((await page.evaluate(() => getComputedStyle(document.documentElement).getPropertyValue('--accent'))).trim().toUpperCase(), '#00E5FF');
    await page.close();
});

test('Host: gemerkte Fensterposition, zurückgesetzte Einstellungen, Beenden', async () => {
    const page = await open();
    await settle(page);
    await page.evaluate(() => {
        const prefs = { ...window.nexus.store.snapshot('prefs'), menuCentered: false, menuX: 100, menuY: 200 };
        window.nexus.receive({ type: 'init', profile: window.nexus.store.snapshot('profile'), prefs });
    });
    await settle(page, 200);
    let b = await box(page, '#win');
    assert.ok(Math.abs(b.x - 100) <= 1 && Math.abs(b.y - 200) <= 1, `Fenster an der gemerkten Stelle (${b.x}, ${b.y})`);

    // Der Host lehnt einen Wert ab und schickt den gültigen Stand zurück.
    await page.evaluate(() => window.nexus.receive({ type: 'prefs', prefs: { ...window.nexus.store.snapshot('prefs'), accentColor: '#00E5FF' } }));
    await settle(page, 150);
    assert.equal((await page.evaluate(() => getComputedStyle(document.documentElement).getPropertyValue('--accent'))).trim().toUpperCase(), '#00E5FF');
    assert.equal(await page.evaluate(() => window.nexus.sent.some((m) => m.type === 'set' && m.path === 'accentColor')), false, 'Rückmeldung des Hosts wird nicht zurückgeschickt');
    b = await box(page, '#win');
    assert.ok(Math.abs(b.x - 100) <= 1, 'Position bleibt');

    await page.click('#win [data-action="quit"]');
    assert.ok(await page.locator('.modal').isVisible());
    await page.keyboard.press('Escape');
    assert.equal(await page.locator('.modal').count(), 0);
    assert.equal(await page.evaluate(() => window.nexus.sent.some((m) => m.type === 'quit')), false, 'Esc bricht ab');
    await page.click('#win [data-action="quit"]');
    await page.click('.modal .btn-danger');
    assert.deepEqual(await page.evaluate(() => window.nexus.sent.at(-1)), { type: 'quit' });
    await page.close();
});

test('Vorschau lädt das eigene Modell mit Farben; ohne Knochen werden die Gelenke geschätzt', async () => {
    const page = await open();
    await settle(page, 600);
    const model = await page.evaluate(async () => {
        const { loadGlb } = await import('./js/glb.js');
        const own = await loadGlb('../assets/models/character.glb'), fallback = await loadGlb('../assets/models/operator.glb');
        const lit = (() => {  // zeichnet die Vorschau etwas Farbiges?
            const gl = document.querySelector('.stage-gl');
            const probe = document.createElement('canvas');
            probe.width = gl.width;
            probe.height = gl.height;
            const ctx = probe.getContext('2d');
            ctx.drawImage(gl, 0, 0);
            const data = ctx.getImageData(0, 0, probe.width, probe.height).data;
            let count = 0;
            for (let i = 3; i < data.length; i += 4) count += data[i] > 0 ? 1 : 0;
            return count;
        })();
        return {
            points: own.positions.length / 3, triangles: own.indices.length / 3, colors: own.colors ? own.colors.length / 3 : 0, estimated: own.estimated,
            height: own.max[1] - own.min[1], joints: own.joints, floor: own.floor, fallbackFloor: fallback.floor, maxColor: own.colors ? Math.max(...own.colors) : 0,
            fallbackColors: fallback.colors, fallbackEstimated: fallback.estimated, used: window.nexus.modelUrl(), lit,
        };
    });
    assert.equal(model.points, 4423);
    assert.equal(model.triangles, 8862);
    assert.equal(model.colors, 4423, 'Farben an jedem Punkt');
    assert.ok(model.maxColor > 0.5 && model.maxColor <= 1, 'Farben liegen in 0..1');
    assert.equal(model.estimated, true);
    assert.ok(Math.abs(model.height - 1.8) < 0.01, `Höhe ${model.height}`);
    // Das Modell steht auf einem Sockel (untere 30 %): Füße und Box beginnen darüber, nicht am Boden.
    const j = model.joints;
    assert.ok(Math.abs(model.floor - 0.54) < 0.08, `Sockel erkannt, Oberkante bei ${model.floor}`);
    assert.equal(model.fallbackFloor, 0, 'Modell ohne Sockel: Boden bei 0');
    assert.ok(j.head[1] > 1.55 && j.head[1] < 1.8, `Kopf oben (${j.head[1]})`);
    assert.ok(j.l_foot[1] >= model.floor && j.l_foot[1] < model.floor + 0.15 && j.r_foot[1] < model.floor + 0.15, 'Füße stehen auf dem Sockel');
    assert.ok(j.head[1] > j.neck[1] && j.neck[1] > j.chest[1] && j.chest[1] > j.hips[1] && j.hips[1] > j.l_knee[1] && j.l_knee[1] > j.l_foot[1], 'Reihenfolge von Kopf bis Fuß');
    assert.ok(j.l_shoulder[0] > j.r_shoulder[0] && j.l_foot[0] > j.r_foot[0] && j.l_knee[0] > j.r_knee[0], 'linke Seite links, rechte rechts');
    for (const [name, [x, , z]] of Object.entries(j)) assert.ok(Math.abs(x) < 0.45 && Math.abs(z) < 0.45, `${name} liegt im Körper`);
    assert.equal(model.fallbackColors, null);
    assert.equal(model.fallbackEstimated, false);
    assert.ok(model.used.endsWith('character.glb'), `verwendet ${model.used}`);
    assert.ok(model.lit > 2000, `Vorschau zeichnet das Modell (${model.lit} Pixel)`);
    await page.close();
});

test('Bilder aller Tabs (1920 x 1080) und der Mindestgröße', async () => {
    const page = await open();
    await settle(page, 900);
    for (const [i, tab] of TABS.entries()) {
        await page.click(`#tabs [data-tab="${tab}"]`);
        await page.mouse.move(960, 1040);
        await settle(page, 700);
        await page.screenshot({ path: path.join(shots, `${String(i + 1).padStart(2, '0')}_${tab}.png`) });
    }
    await page.close();
    const small = await open({ viewport: { width: 1280, height: 720 } });
    await settle(small, 800);
    const b = await box(small, '#win');
    const top = await box(small, '#topbar');
    assert.ok(b.x >= 0 && b.x + b.width <= 1280 && b.y >= top.height && b.y + b.height <= 720, 'Fenster passt bei 1280 x 720 ins Bild');
    await small.screenshot({ path: path.join(shots, '09_players_1280x720.png') });
    await small.close();
});
