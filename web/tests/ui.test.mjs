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
// web/js ist kein Node-Paket: options.js (ES-Modul ohne Importe) als Daten-URL laden.
const { TABS: OPTION_TABS } = await import(`data:text/javascript;base64,${fs.readFileSync(path.join(root, 'web/js/options.js')).toString('base64')}`);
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
    // Im Browser steht ohne gespeichertes Discord-Profil der Anmeldeschirm vor dem Overlay.
    if (!options.signedOut) await page.addInitScript(() => localStorage.setItem('nexus_discord_profile', JSON.stringify({ id: '1', username: 'tester', displayName: 'Tester' })));
    await page.goto(base);
    if (options.signedOut) return page;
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

test('Anmeldeschirm: übersetzt, Sprachwahl per Flagge, Fehler des Dienstes verständlich', async () => {
    const page = await open({ signedOut: true });
    await page.route('**/auth/start', (route) => route.fulfill({ status: 429, body: '' }));
    await page.waitForSelector('#login-gate:not([hidden])');
    assert.ok(await page.locator('#overlay').isHidden(), 'Overlay erst nach der Anmeldung');
    assert.equal(await page.textContent('.login-btn-label'), 'Sign in with Discord');
    await page.waitForFunction(() => window.nexus?.ready === true);
    assert.equal(await page.textContent('.login-version'), 'Overlay · v0.9.3', 'Version schon vor der Anmeldung');
    assert.equal(await page.locator('.login-lang .flag').count(), 2, 'Flaggen als SVG statt Emoji');
    await page.click('.login-lang [aria-label="Deutsch"]');
    assert.equal(await page.textContent('.login-btn-label'), 'Mit Discord anmelden');
    assert.equal(await page.getAttribute('.login-lang [aria-label="Deutsch"]', 'aria-checked'), 'true');
    await page.click('.login-btn');
    await page.waitForSelector('.login-status.is-error');
    assert.equal(await page.textContent('.login-status'), 'Zu viele Versuche. Warte eine Minute.');
    assert.equal(await page.textContent('.login-btn-label'), 'Erneut versuchen');
    await page.screenshot({ path: path.join(shots, '00_anmeldung.png') });
    assert.deepEqual(errors.filter((e) => !e.includes('429')), []);
    errors.length = 0;
    await page.close();
});

test('Kopfleiste schwebt oben über die Breite, rahmenlos, Hintergrund bleibt frei', async () => {
    const page = await open();
    const b = await box(page, '#topbar');
    assert.equal(b.x, 16);
    assert.equal(b.y, 12);
    assert.equal(b.width, 1920 - 32);
    const look = await page.evaluate(() => {
        const style = (sel, pseudo) => getComputedStyle(document.querySelector(sel), pseudo ?? null);
        return { bar: style('#topbar').borderBottomWidth, win: style('#win').borderTopWidth, dim: style('#overlay', '::before').content, grain: style('#overlay', '::after').content };
    });
    assert.deepEqual(look, { bar: '0px', win: '0px', dim: 'none', grain: 'none' }, 'keine Rahmen, keine Abdunkelung, kein Korn');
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
    const above = top.y + top.height + 12;
    assert.ok(Math.abs(b.y + b.height / 2 - (above + (1080 - above) / 2)) <= 1, 'senkrecht mittig unter der Kopfleiste');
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
    await page.keyboard.type('fog');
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
    assert.equal((await page.textContent('#tabs [data-tab="players"] .tab-label')).trim(), 'Players', 'Englisch ist Vorgabe');
    assert.equal(await page.locator('#topbar .lang-switch .flag').count(), 2, 'Flaggen als SVG statt Emoji');
    await page.click('#topbar .lang-switch [aria-label="Deutsch"]');
    await settle(page, 150);
    assert.equal((await page.textContent('#tabs [data-tab="players"] .tab-label')).trim(), 'Spieler');
    assert.equal(await page.evaluate(() => window.nexus.store.get('prefs', 'language')), 0);
    assert.deepEqual(await page.evaluate(() => window.nexus.sent.at(-1)), { type: 'set', store: 'prefs', path: 'language', value: 0 }, 'dem Host gemeldet');
    // Tastatur: die Gruppe ist ein Tab-Stopp, Pfeiltasten wechseln, der Fokus bleibt auf der gewählten Flagge.
    assert.deepEqual(await page.$$eval('#topbar .lang-btn', (els) => els.map((el) => el.tabIndex)), [-1, 0]);
    await page.focus('#topbar .lang-btn[aria-checked="true"]');
    await page.keyboard.press('ArrowLeft');
    await settle(page, 150);
    assert.equal((await page.textContent('#tabs [data-tab="players"] .tab-label')).trim(), 'Players');
    assert.equal(await page.evaluate(() => document.activeElement.getAttribute('aria-label')), 'English', 'Fokus folgt der Auswahl');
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

test('Loot: Gegenstandsliste mit Suche, Zählern und Einzelauswahl', async () => {
    const page = await open();
    // Die Erwartungen unten beziehen sich auf die deutschen Gegenstandsnamen.
    await page.evaluate(() => window.nexus.store.set('prefs', 'language', 0));
    await page.click('#tabs [data-tab="loot"]');
    await page.waitForSelector('.item-row');
    const all = await page.evaluate(() => window.nexus.items());
    assert.ok(all.length > 1300, `${all.length} Gegenstände geladen`);
    assert.ok((await page.locator('.item-row').count()) < 60, 'nur die sichtbaren Zeilen stehen im Dokument');

    // Standard: Waffen, Munition, Medizin an, Tier ab 1 -> alles aus diesen drei Kategorien ist aktiv.
    const inCategory = (c) => all.filter((item) => item.category === c).length;
    const active = inCategory(0) + inCategory(1) + inCategory(2);
    assert.equal(await page.textContent('.item-count [data-count="active"]'), String(active));
    assert.equal(await page.textContent('.item-count [data-count="picked"]'), '0');
    assert.equal((await page.textContent('[data-row="loot.categories"] .chip >> nth=0')).replace(/\D/g, ''), String(inCategory(0)), 'Zähler am Chip Waffen');

    await page.evaluate(() => window.nexus.store.set('profile', 'loot.minTier', 3));
    const tier3 = all.filter((item) => item.category <= 2 && item.tier >= 3).length;
    assert.equal(await page.textContent('.item-count [data-count="active"]'), String(tier3), 'Mindest-Tier wirkt');
    await page.evaluate(() => window.nexus.store.set('profile', 'loot.minTier', 1));

    await page.fill('.item-search', 'akm');
    await settle(page, 150);
    const rows = await page.locator('.item-row').allTextContents();  // Anzeigename und Klassenname
    assert.ok(rows.length >= 3 && rows.every((text) => /akm/i.test(text)), `jede Zeile enthält den Suchbegriff: ${rows.slice(0, 4)}`);
    assert.equal(await page.locator('.item-row .item-class').first().textContent(), 'AKM', 'bester Treffer zuerst');

    const first = page.locator('.item-row').first();
    assert.equal(await first.getAttribute('aria-checked'), 'false');
    await first.click();
    assert.equal(await page.locator('.item-row').first().getAttribute('aria-checked'), 'true');
    assert.deepEqual(await page.evaluate(() => window.nexus.store.get('profile', 'loot.items')), ['AKM']);
    assert.deepEqual(await page.evaluate(() => window.nexus.sent.at(-1)), { type: 'set', store: 'profile', path: 'loot.items', value: ['AKM'] });
    assert.equal(await page.textContent('.item-count [data-count="picked"]'), '1');

    // Kategorie Waffen aus: die AKM bleibt aktiv, weil sie einzeln gewählt ist; andere Waffen nicht.
    await page.evaluate(() => window.nexus.store.set('profile', 'loot.categories', [false, true, true, false, false, false, false, false]));
    await settle(page, 100);
    assert.equal(await page.locator('.item-row').first().evaluate((el) => el.classList.contains('is-active')), true);
    assert.equal(await page.locator('.item-row >> nth=1').evaluate((el) => el.classList.contains('is-active')), false);

    await page.fill('.item-search', '');
    await page.click('.item-only');
    await settle(page, 100);
    assert.equal(await page.locator('.item-row').count(), 1, 'nur ausgewählte');
    await page.locator('.item-row').first().click();
    assert.deepEqual(await page.evaluate(() => window.nexus.store.get('profile', 'loot.items')), []);
    assert.equal(await page.locator('.item-row').count(), 0);
    assert.ok(await page.locator('.item-list .empty').isVisible());
    await page.click('.item-only');

    await page.fill('.item-search', 'verband');
    await settle(page, 150);
    assert.ok((await page.locator('.item-row').count()) >= 1, 'Suche nach dem deutschen Namen');
    await page.evaluate(() => window.nexus.store.set('prefs', 'language', 1));
    await page.waitForSelector('.item-row');
    await page.fill('.item-search', 'bandage');
    await settle(page, 150);
    assert.match(await page.locator('.item-row .item-name').first().textContent(), /bandage/i, 'englische Namen nach dem Sprachwechsel');
    await page.close();
});

test('Ohne Figur-Vorschau: Players, Infected und Aim nutzen drei Kartenspalten, Radar behält seine Vorschau', async () => {
    const page = await open();
    for (const tab of ['players', 'infected', 'aim']) {
        await page.click(`#tabs [data-tab="${tab}"]`);
        await settle(page, 200);
        assert.equal(await page.locator('#win .preview').count(), 0, `${tab}: keine Vorschau`);
        assert.equal(await page.locator('#win .cards.cols-3 > .col > .card').count(), 3, `${tab}: drei Karten in drei Spalten`);
    }
    await page.click('#tabs [data-tab="radar"]');
    await settle(page, 200);
    assert.ok(await page.locator('#win .preview .preview-canvas').isVisible(), 'Radar zeichnet weiter');
    await page.close();
});

test('Verbindungen: jede Option hat ihr Gegenstück im Host (Pfad, Typ, Bereich)', () => {
    const defaults = JSON.parse(fs.readFileSync(path.join(root, 'web/dev/defaults.json'), 'utf8'));
    const node = (p) => p.split('.').reduce((n, k) => n && (n.properties?.[k] ?? (/^\d+$/.test(k) ? n.items : undefined)), defaults.profileSchema);
    const problems = [];
    for (const tab of OPTION_TABS) {
        for (const card of tab.cards) {
            for (const row of card.rows) {
                if (!row.path) continue;
                const where = `${tab.id} › ${row.label} (${row.path})`;
                if (row.store === 'prefs') {
                    if (!(row.path.split('.')[0] in defaults.prefs)) problems.push(`${where}: fehlt in den Einstellungen des Hosts`);
                    continue;
                }
                const n = node(row.path);
                if (!n) {
                    problems.push(`${where}: fehlt im Profil-Schema des Hosts`);
                    continue;
                }
                for (const extra of [row.color, row.dep].filter(Boolean)) if (!node(extra)) problems.push(`${where}: ${extra} fehlt im Profil-Schema`);
                if ((row.kind === 'toggle' || row.kind === 'master') && n.type !== 'boolean' && n.items?.type !== 'boolean') problems.push(`${where}: Host erwartet ${n.type}`);
                if (row.kind === 'slider' && ((n.minimum !== undefined && row.min < n.minimum) || (n.maximum !== undefined && row.max > n.maximum)))
                    problems.push(`${where}: Regler ${row.min}–${row.max}, Host erlaubt ${n.minimum}–${n.maximum}`);
                if (row.kind === 'dropdown' && Array.isArray(row.items) && n.maximum !== undefined && row.items.length - 1 > n.maximum)
                    problems.push(`${where}: ${row.items.length} Einträge, Host erlaubt bis Index ${n.maximum}`);
                if (row.kind === 'segments' && (Math.min(...row.values) < n.minimum || Math.max(...row.values) > n.maximum)) problems.push(`${where}: Stufen außerhalb ${n.minimum}–${n.maximum}`);
                if (row.kind === 'chips' && Array.isArray(row.items) && n.maxItems !== undefined && row.items.length !== n.maxItems) problems.push(`${where}: ${row.items.length} Chips, Host erwartet ${n.maxItems}`);
            }
        }
    }
    assert.deepEqual(problems, []);
});

test('Taste Ende beendet das Overlay: einstellbar unter Misc, angezeigt im Anmeldeschirm und in der Fußzeile', async () => {
    const gate = await open({ signedOut: true });
    await gate.waitForFunction(() => window.nexus?.ready === true);
    await settle(gate, 300);
    assert.match(await gate.textContent('.login-keys'), /Insert show\/hide·End quits the overlay/);
    await gate.click('.login-lang [aria-label="Deutsch"]');
    assert.match(await gate.textContent('.login-keys'), /Einfg ein\/aus·Ende beendet das Overlay/, 'deutsche Tastenbeschriftung');
    await gate.close();

    const page = await open();
    await page.click('#tabs [data-tab="misc"]');
    await settle(page, 200);
    assert.equal(await page.textContent('[data-row="quitKey"] .keybind'), 'End');
    assert.equal(await page.textContent('#win .foot-quit'), 'End');
    await page.focus('#search');
    await page.keyboard.press('End');
    assert.ok(!(await page.evaluate(() => window.nexus.sent.some((m) => m.type === 'quit'))), 'beim Tippen bewegt Ende nur den Cursor');
    await page.evaluate(() => document.activeElement.blur());
    await page.keyboard.press('End');
    assert.deepEqual(await page.evaluate(() => window.nexus.sent.at(-1)), { type: 'quit' }, 'Ende beendet ohne Rückfrage');
    // Umbelegen auf F10: die Einstellung geht an den Host, die Fußzeile folgt.
    await page.click('[data-row="quitKey"] .keybind');
    await page.keyboard.press('F10');
    assert.deepEqual(await page.evaluate(() => window.nexus.sent.at(-1)), { type: 'set', store: 'prefs', path: 'quitKey', value: 'F10' });
    assert.equal(await page.textContent('#win .foot-quit'), 'F10');
    await page.close();
});

test('Im Host fängt das Fenster nur dort Klicks ab, wo die Oberfläche etwas zeigt (Browser und Desktop bleiben bedienbar)', async () => {
    const page = await browser.newPage({ viewport: { width: 1920, height: 1080 } });
    page.on('pageerror', (e) => errors.push(String(e)));
    await page.addInitScript(() => {
        const listeners = [];
        window.chrome = { webview: { sent: [], addEventListener: (type, fn) => listeners.push(fn), postMessage(m) { this.sent.push(m); }, emit: (data) => listeners.forEach((fn) => fn({ data })) } };
    });
    const region = () => page.evaluate(() => window.chrome.webview.sent.filter((m) => m.type === 'region').at(-1)?.rects ?? null);
    const area = (rects) => rects.reduce((sum, [, , w, h]) => sum + w * h, 0);
    await page.goto(base);
    await page.evaluate(async () => {
        const d = await (await fetch('dev/defaults.json')).json();
        window.chrome.webview.emit({ type: 'init', profile: d.profile, prefs: d.prefs, slots: [], activeSlot: '', user: { name: 'Host', initials: 'HO', id: '1', role: 'RoleUser' }, stats: [], system: { adapter: 'WebView2', frameMs: 1, version: '0.9.3', maps: [], model: '' } });
    });
    await page.waitForSelector('#login-gate:not([hidden])');
    await settle(page, 600);
    let rects = await region();
    const card = await box(page, '.login-card');
    assert.equal(rects.length, 1, 'beim Anmelden nur die Karte');
    assert.ok(rects[0][0] <= card.x && rects[0][0] + rects[0][2] >= card.x + card.width && area(rects) < 1920 * 1080 * 0.15, `Karte statt Vollbild: ${rects}`);

    await page.click('.login-btn');
    await page.evaluate(() => window.chrome.webview.emit({ type: 'auth', phase: 'signedIn', error: '', profile: { id: '190558638067163226', username: 'tako', displayName: 'Tako', avatarUrl: '' } }));
    await page.waitForSelector('#login-gate', { state: 'hidden' });
    await settle(page, 600);
    rects = await region();
    const top = await box(page, '#topbar'), w = await box(page, '#win');
    assert.equal(rects.length, 2, 'Kopfleiste und Fenster');
    assert.ok(rects.some(([x, y, rw, rh]) => x <= w.x && y <= w.y && x + rw >= w.x + w.width && y + rh >= w.y + w.height), 'Fenster liegt in der Fläche');
    assert.ok(rects.some(([x, y, rw]) => x <= top.x && y <= top.y && x + rw >= top.x + top.width), 'Kopfleiste liegt in der Fläche');
    assert.ok(area(rects) < 1920 * 1080 * 0.6, 'der Rest des Bildschirms bleibt frei');
    assert.ok(Math.abs(w.x + w.width / 2 - 960) <= 2, `Fenster nach der Anmeldung mittig (${w.x})`);
    assert.equal(await page.inputValue('#topbar .num'), '350', 'Kopfleiste nach der Anmeldung gefüllt');
    assert.equal(await page.evaluate(() => getComputedStyle(document.getElementById('login-gate')).backdropFilter), 'none');

    await page.click('[data-row="players.corner"] .dropdown');
    await settle(page, 300);
    assert.equal((await region()).length, 3, 'offene Auswahlliste kommt dazu');
    await page.keyboard.press('Escape');
    await page.mouse.move(5, 1070);
    await page.keyboard.press('Insert');
    await settle(page, 600);
    assert.deepEqual(await region(), [], 'ausgeblendet fängt das Fenster nichts ab');
    await page.close();
});

test('Verbindungen: im Host läuft die Anmeldung über die Brücke, die Profilkarte zeigt das Discord-Profil', async () => {
    const page = await browser.newPage({ viewport: { width: 1920, height: 1080 } });
    page.on('pageerror', (e) => errors.push(String(e)));
    // Nachgestellter WebView2-Host: merkt sich gesendete Nachrichten und kann selbst welche zustellen.
    await page.addInitScript(() => {
        const listeners = [];
        window.chrome = { webview: { sent: [], addEventListener: (type, fn) => listeners.push(fn), postMessage(m) { this.sent.push(m); }, emit: (data) => listeners.forEach((fn) => fn({ data })) } };
    });
    await page.goto(base);
    await page.waitForSelector('#login-gate:not([hidden])');
    assert.ok(await page.evaluate(() => window.chrome.webview.sent.some((m) => m.type === 'ready')), 'Oberfläche meldet sich beim Host');
    await page.evaluate(async () => {
        const d = await (await fetch('dev/defaults.json')).json();
        window.chrome.webview.emit({ type: 'init', profile: d.profile, prefs: d.prefs, slots: [], activeSlot: '', user: { name: 'Host', initials: 'HO', id: '1', role: 'RoleUser' }, stats: [], system: { adapter: 'WebView2', frameMs: 1, version: '0.9.3', maps: [], model: '' } });
    });
    await page.click('.login-btn');
    assert.ok(await page.evaluate(() => window.chrome.webview.sent.some((m) => m.type === 'login')), 'Anmeldung wird beim Host angestoßen');
    await page.evaluate(() => window.chrome.webview.emit({ type: 'auth', phase: 'waiting', error: '' }));
    assert.equal(await page.textContent('.login-status'), 'Finish signing in in your browser. This window picks up your profile automatically.');
    await page.evaluate(() => window.chrome.webview.emit({ type: 'auth', phase: 'signedIn', error: '', profile: { id: '190558638067163226', username: 'tako', displayName: 'Tako Hub', avatarUrl: '' } }));
    await page.waitForSelector('#login-gate', { state: 'hidden' });
    const placed = await box(page, '#win');
    assert.ok(Math.abs(placed.x + placed.width / 2 - 960) <= 2, `Fenster nach der Anmeldung mittig (${placed.x})`);
    await page.click('#tabs [data-tab="config"]');
    await settle(page, 300);
    assert.equal(await page.getAttribute('.profile', 'data-source'), 'discord');
    assert.equal(await page.textContent('.profile-name'), 'Tako Hub');
    assert.equal(await page.textContent('.profile-id'), '@tako · ID 190558638067163226');
    assert.equal(await page.textContent('.profile-avatar'), 'TH');
    assert.equal(await page.textContent('#topbar .avatar-initials'), 'TH');
    await page.close();
});

// Zählt die Bildanforderungen einer Sekunde; laufende Schleifen holen requestAnimationFrame bei jedem Bild neu.
const framesPerSecond = (page) => page.evaluate(() => new Promise((done) => {
    let n = 0;
    const raf = window.requestAnimationFrame;
    window.requestAnimationFrame = (cb) => (++n, raf.call(window, cb));
    setTimeout(() => {
        window.requestAnimationFrame = raf;
        done(n);
    }, 1000);
}));

test('Leistung: hinter dem Anmeldeschirm und ausgeblendet läuft keine Animation', async () => {
    const gate = await open({ signedOut: true });
    await gate.waitForFunction(() => window.nexus?.ready === true);
    await settle(gate, 300);
    assert.equal(await framesPerSecond(gate), 0, 'Anmeldeschirm: keine Glut, keine Vorschau dahinter');
    await gate.close();
    const page = await open();
    await settle(page, 300);
    assert.ok(await framesPerSecond(page) > 0, 'sichtbar: Vorschau und Glut laufen');
    await page.mouse.move(5, 1070);
    await page.keyboard.press('Insert');
    await settle(page, 400);
    assert.equal(await framesPerSecond(page), 0, 'ausgeblendet: alles steht');
    await page.close();
});

test('Kleine Bildschirme und Skalierung: nichts abgeschnitten, Slot-Liste sichtbar', async () => {
    // 1280 x 720 entspricht Full HD bei 150 %, 1536 x 864 bei 125 %.
    for (const viewport of [{ width: 1280, height: 720 }, { width: 1366, height: 768 }, { width: 1536, height: 864 }]) {
        const page = await open({ viewport });
        for (const tab of TABS) {
            await page.click(`#tabs [data-tab="${tab}"]`);
            await settle(page, 150);
            const cut = await page.evaluate(() => [...document.querySelectorAll('#win .row-name, #win .card-title, #win .slot-name')]
                .filter((el) => el.getClientRects().length && el.scrollWidth > el.clientWidth + 1).map((el) => el.textContent));
            assert.deepEqual(cut, [], `${viewport.width}x${viewport.height} ${tab}: abgeschnitten`);
        }
        const list = await box(page, '.slot-list');
        assert.ok(list.height >= 60, `${viewport.width}x${viewport.height}: Slot-Liste ${list.height}px hoch`);
        await page.close();
    }
});

test('Akzentfarbe erreicht jedes Element: nach dem Wechsel bleibt nirgends das alte Rot', async () => {
    const page = await open();
    await page.evaluate(() => window.nexus.store.set('prefs', 'accentColor', '#00E5FF'));
    const leftovers = [];
    for (const tab of TABS) {
        await page.click(`#tabs [data-tab="${tab}"]`);
        await settle(page, 200);
        leftovers.push(...await page.evaluate((tabId) => {
            // Ausgenommen: Flaggen, Farbfelder der Einstellungen (ESP-Farben) und die Palette selbst.
            const skip = '.flag, .flag *, .swatch, .accent-presets *, .palette *';
            const red = (r, g, b) => r > 150 && g < r * 0.45 && b < r * 0.55 && b > g * 0.9;
            const found = new Set();
            for (const el of document.querySelectorAll('#topbar *, #win *')) {
                if (!el.getClientRects().length || el.matches(skip)) continue;
                for (const pseudo of [null, '::before', '::after']) {
                    const cs = getComputedStyle(el, pseudo);
                    if (pseudo && cs.content === 'none') continue;
                    for (const prop of ['color', 'backgroundColor', 'backgroundImage', 'boxShadow', 'borderTopColor', 'fill', 'stroke']) {
                        for (const m of String(cs[prop]).matchAll(/rgba?\(([\d.]+),\s*([\d.]+),\s*([\d.]+)/g))
                            if (red(+m[1], +m[2], +m[3])) found.add(`${tabId}: ${el.tagName.toLowerCase()}.${String(el.className?.baseVal ?? el.className).split(' ')[0]}${pseudo ?? ''} ${prop}`);
                    }
                }
            }
            return [...found];
        }, tab));
    }
    assert.deepEqual(leftovers, []);
    assert.equal(await page.evaluate(() => getComputedStyle(document.documentElement).getPropertyValue('--accent-rgb').trim()), '0 229 255', 'Glut und Radar lesen --accent-rgb');
    await page.close();
});

// Kontrast jedes sichtbaren Texts gegen alle durchscheinenden Schichten darüber, auf einem gedachten Spielbild.
function contrasts(backdrop) {
    const parse = (s) => {
        let m = s.match(/rgba?\(([\d.]+),\s*([\d.]+),\s*([\d.]+)(?:,\s*([\d.]+))?\)/);
        if (m) return [+m[1], +m[2], +m[3], m[4] === undefined ? 1 : +m[4]];
        m = s.match(/color\(srgb ([\d.e-]+) ([\d.e-]+) ([\d.e-]+)(?: \/ ([\d.]+))?\)/);
        return m ? [m[1] * 255, m[2] * 255, m[3] * 255, m[4] === undefined ? 1 : +m[4]] : [0, 0, 0, 0];
    };
    const over = (top, bottom) => [0, 1, 2].map((i) => top[i] * top[3] + bottom[i] * (1 - top[3]));
    const lum = (c) => {
        const [r, g, b] = c.map((v) => ((v /= 255) <= 0.04045 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4));
        return 0.2126 * r + 0.7152 * g + 0.0722 * b;
    };
    const out = [];
    for (const el of document.querySelectorAll('#topbar *, #win *')) {
        const text = [...el.childNodes].filter((n) => n.nodeType === 3).map((n) => n.textContent.trim()).join('');
        const r = el.getBoundingClientRect();
        if (!text || r.width === 0 || el.closest('[hidden], [aria-disabled="true"], :disabled')) continue;
        const chain = [];
        for (let n = el; n && n !== document.body; n = n.parentElement) chain.unshift(n);
        const bg = chain.reduce((under, n) => over(parse(getComputedStyle(n).backgroundColor), under), backdrop);
        const [a, b] = [lum(over(parse(getComputedStyle(el).color), bg)), lum(bg)].sort((x, y) => y - x);
        out.push({ where: `${el.className || el.tagName} "${text.slice(0, 20)}"`, ratio: (a + 0.05) / (b + 0.05) });
    }
    return out;
}

test('Kontrast: auf dunklem Spielbild jeder Text ≥ 4,5:1, auf grellem Schnee ≥ 3,5:1', async () => {
    const page = await open();
    for (const tab of TABS) {
        await page.click(`#tabs [data-tab="${tab}"]`);
        await settle(page, 150);
        for (const [backdrop, min] of [[[10, 17, 32], 4.5], [[240, 244, 247], 3.5]]) {
            const weak = (await page.evaluate(contrasts, backdrop)).filter((c) => c.ratio < min);
            assert.deepEqual(weak.map((c) => `${tab}: ${c.where} ${c.ratio.toFixed(2)}`), [], `Kontrast unter ${min}:1`);
        }
    }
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
