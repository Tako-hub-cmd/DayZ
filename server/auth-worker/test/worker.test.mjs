// Prüft den Dienst lokal in workerd (Miniflare). Discord wird durch eine Attrappe ersetzt.
import assert from 'node:assert/strict';
import { after, before, test } from 'node:test';
import { Miniflare, Response as MfResponse } from 'miniflare';
import { SessionState, equalDigest } from '../src/session.mjs';

const ORIGIN = 'https://auth.test';
const SECRET = 'test-client-secret';
const discord = { calls: [], tokenOk: true, user: { id: '123456789012345678', username: 'tester', global_name: 'Test Nutzer', avatar: 'abc123' } };

function makeWorker(bindings) {
  return new Miniflare({
    modules: true,
    modulesRules: [{ type: 'ESModule', include: ['**/*.mjs'] }],
    scriptPath: new URL('../src/worker.mjs', import.meta.url).pathname,
    compatibilityDate: '2026-08-01',
    durableObjects: { SESSIONS: { className: 'OAuthSession', useSQLite: true } },
    bindings,
    // Alle ausgehenden Anfragen landen hier statt bei Discord.
    outboundService: async (request) => {
      const url = new URL(request.url);
      const body = request.method === 'POST' ? await request.text() : '';
      discord.calls.push({ path: url.pathname, body, auth: request.headers.get('authorization') });
      if (url.pathname === '/api/oauth2/token') return discord.tokenOk ? MfResponse.json({ access_token: 'discord-access-token' }) : new MfResponse('{}', { status: 400 });
      if (url.pathname === '/api/v10/users/@me') return MfResponse.json(discord.user);
      return new MfResponse('{}');
    },
  });
}

let mf;
before(() => {
  mf = makeWorker({ PUBLIC_ORIGIN: ORIGIN, DISCORD_CLIENT_ID: '111111111111111111', DISCORD_CLIENT_SECRET: SECRET });
});
after(() => mf.dispose());

const call = (path, init = {}) => mf.dispatchFetch(ORIGIN + path, { redirect: 'manual', ...init });
const postJson = (path, body) => call(path, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(body) });

async function begin() {
  const started = await call('/auth/start', { method: 'POST' });
  assert.equal(started.status, 201);
  const s = await started.json();
  const redirect = await call(new URL(s.authorizationUrl).pathname + new URL(s.authorizationUrl).search);
  const cookie = (redirect.headers.get('set-cookie') || '').split(';')[0];
  return { ...s, redirect, cookie };
}

test('Zustand: Token-Vergleich und einmalige Abholung', () => {
  const data = new Map();
  const state = new SessionState({ get: (k) => data.get(k), put: (k, v) => data.set(k, structuredClone(v)) });
  assert.equal(equalDigest('ab', 'ab'), true);
  assert.equal(equalDigest('ab', 'ac'), false);
  assert.equal(equalDigest('ab', 'abc'), false);
  assert.equal(state.initialize('tok', 1000), true);
  assert.equal(state.initialize('tok', 1000), false);
  assert.equal(state.claim('n', 1), false, 'ohne Browser kein Abschluss');
  assert.equal(state.browser('n', 1), true);
  assert.equal(state.browser('m', 1), false, 'zweiter Browser wird abgelehnt');
  assert.equal(state.claim('x', 1), false, 'fremder Browser wird abgelehnt');
  assert.equal(state.claim('n', 1), true);
  assert.equal(state.claim('n', 1), false, 'Rückkehr nur einmal');
  assert.deepEqual(state.poll('tok', 1), { status: 'pending' });
  assert.equal(state.complete({ id: '1' }, 1), true);
  assert.deepEqual(state.poll('bad', 1), { status: 'forbidden' });
  assert.deepEqual(state.poll('tok', 1), { status: 'complete', profile: { id: '1' } });
  assert.deepEqual(state.poll('tok', 1), { status: 'consumed' });
  assert.deepEqual(state.poll('tok', 2000), { status: 'expired' });
});

test('Health nennt keine Geheimnisse', async () => {
  const r = await call('/auth/health');
  assert.equal(r.status, 200);
  const text = await r.text();
  assert.deepEqual(JSON.parse(text), { service: 'auth-worker', configured: true, clientId: '111111111111111111', callbackUrl: ORIGIN + '/auth/callback' });
  assert.ok(!text.includes(SECRET));
});

test('Fremder Host und unbekannte Pfade werden abgelehnt', async () => {
  assert.equal((await mf.dispatchFetch('https://evil.test/auth/start', { method: 'POST' })).status, 400);
  assert.equal((await call('/auth/unknown')).status, 404);
  assert.equal((await call('/auth/start')).status, 405);
});

test('Vollständige Anmeldung: Profil kommt genau einmal an, Secret bleibt beim Dienst', async () => {
  discord.calls.length = 0;
  const s = await begin();
  assert.match(s.sessionId, /^[a-f0-9]{64}$/);
  assert.match(s.pollToken, /^[a-f0-9]{64}$/);
  assert.equal(s.authorizationUrl, ORIGIN + '/auth/authorize?state=' + s.sessionId);
  assert.equal(s.redirect.status, 302);
  const target = new URL(s.redirect.headers.get('location'));
  assert.equal(target.origin + target.pathname, 'https://discord.com/oauth2/authorize');
  assert.equal(target.searchParams.get('client_id'), '111111111111111111');
  assert.equal(target.searchParams.get('redirect_uri'), ORIGIN + '/auth/callback');
  assert.equal(target.searchParams.get('scope'), 'identify');
  assert.equal(target.searchParams.get('state'), s.sessionId);
  assert.ok(!target.toString().includes(SECRET));
  assert.match(s.redirect.headers.get('set-cookie'), /^__Host-external-oauth=[a-f0-9]{64}; Path=\/; Max-Age=600; Secure; HttpOnly; SameSite=Lax$/);

  assert.deepEqual(await (await postJson('/auth/poll', s)).json(), { status: 'pending' });
  assert.equal((await postJson('/auth/poll', { sessionId: s.sessionId, pollToken: 'f'.repeat(64) })).status, 403);

  const noCookie = await call(`/auth/callback?state=${s.sessionId}&code=abc`);
  assert.equal(noCookie.status, 400, 'ohne Cookie des Browsers keine Rückkehr');
  const wrongCookie = await call(`/auth/callback?state=${s.sessionId}&code=abc`, { headers: { cookie: '__Host-external-oauth=' + '0'.repeat(64) } });
  assert.equal(wrongCookie.status, 410, 'fremder Browser kann die Sitzung nicht übernehmen');

  const done = await call(`/auth/callback?state=${s.sessionId}&code=abc`, { headers: { cookie: s.cookie } });
  assert.equal(done.status, 200);
  assert.ok(!(await done.text()).includes(SECRET));
  const exchange = discord.calls.find((c) => c.path === '/api/oauth2/token');
  assert.ok(exchange.body.includes('client_secret=' + SECRET) && exchange.body.includes('code=abc'));
  assert.equal(discord.calls.find((c) => c.path === '/api/v10/users/@me').auth, 'Bearer discord-access-token');
  assert.ok(discord.calls.some((c) => c.path === '/api/oauth2/token/revoke'), 'Discord-Token wird widerrufen');

  const polled = await postJson('/auth/poll', s);
  const text = await polled.text();
  assert.deepEqual(JSON.parse(text), {
    status: 'complete',
    profile: { id: '123456789012345678', username: 'tester', displayName: 'Test Nutzer', avatarUrl: 'https://cdn.discordapp.com/avatars/123456789012345678/abc123.png?size=128' },
  });
  assert.ok(!text.includes('discord-access-token') && !text.includes(SECRET));
  assert.equal((await postJson('/auth/poll', s)).status, 410, 'Profil nur einmal abholbar');
  assert.equal((await call(`/auth/callback?state=${s.sessionId}&code=abc`, { headers: { cookie: s.cookie } })).status, 410, 'Rückkehr nur einmal');
});

test('Abbruch bei Discord und fehlgeschlagener Tausch enden als denied', async () => {
  const a = await begin();
  assert.equal((await call(`/auth/callback?state=${a.sessionId}&error=access_denied`, { headers: { cookie: a.cookie } })).status, 400);
  assert.deepEqual(await (await postJson('/auth/poll', a)).json(), { status: 'denied' });
  const b = await begin();
  discord.tokenOk = false;
  assert.equal((await call(`/auth/callback?state=${b.sessionId}&code=abc`, { headers: { cookie: b.cookie } })).status, 502);
  discord.tokenOk = true;
  assert.deepEqual(await (await postJson('/auth/poll', b)).json(), { status: 'denied' });
});

test('Ungültige Eingaben', async () => {
  assert.equal((await call('/auth/authorize?state=kurz')).status, 400);
  assert.equal((await call('/auth/authorize?state=' + 'a'.repeat(64))).status, 410, 'unbekannte Sitzung');
  assert.equal((await call('/auth/poll', { method: 'POST', body: 'x' })).status, 415);
  assert.equal((await postJson('/auth/poll', { sessionId: 'x', pollToken: 'y' })).status, 400);
  assert.equal((await postJson('/auth/poll', { sessionId: 'a'.repeat(64), pollToken: 'b'.repeat(64) })).status, 410);
  const s = await begin();
  assert.equal((await call(s.authorizationUrl.slice(ORIGIN.length))).status, 410, 'Anmeldeseite je Sitzung nur einmal');
});

test('Ratenbegrenzung: höchstens zehn neue Sitzungen pro Minute und Absender', async () => {
  const ip = { 'CF-Connecting-IP': '203.0.113.9' };
  const codes = [];
  for (let i = 0; i < 12; i++) codes.push((await call('/auth/start', { method: 'POST', headers: ip })).status);
  assert.deepEqual(codes, [...Array(10).fill(201), 429, 429]);
});

test('Ohne Client Secret meldet der Dienst 503', async () => {
  const bare = makeWorker({ PUBLIC_ORIGIN: ORIGIN, DISCORD_CLIENT_ID: '111111111111111111' });
  try {
    assert.equal((await bare.dispatchFetch(ORIGIN + '/auth/start', { method: 'POST' })).status, 503);
    assert.equal((await (await bare.dispatchFetch(ORIGIN + '/auth/health')).json()).configured, false);
  } finally {
    await bare.dispose();
  }
});
