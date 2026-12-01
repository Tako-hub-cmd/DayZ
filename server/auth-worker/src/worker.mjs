// Discord-Anmeldung für die Desktop-Anwendung. Läuft auf <PUBLIC_ORIGIN>/auth/*.
// Das Client Secret liegt nur hier als Secret (DISCORD_CLIENT_SECRET). Die Anwendung erhält ausschließlich das
// geprüfte Profil; Discord-Token werden nach dem Lesen des Profils widerrufen und nie gespeichert.
import { DurableObject } from 'cloudflare:workers';
import { SessionState } from './session.mjs';

const ID = /^[a-f0-9]{64}$/;
const TTL_MS = 600000;
const encoder = new TextEncoder();
const headers = {
  'Cache-Control': 'no-store',
  Pragma: 'no-cache',
  'X-Content-Type-Options': 'nosniff',
  'Referrer-Policy': 'no-referrer',
  'X-Frame-Options': 'DENY',
  'Content-Security-Policy': "default-src 'none'; style-src 'unsafe-inline'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'",
};

function json(body, status = 200) {
  return Response.json(body, { status, headers });
}

function hex(bytes) {
  return [...bytes].map((x) => x.toString(16).padStart(2, '0')).join('');
}

function random() {
  return hex(crypto.getRandomValues(new Uint8Array(32)));
}

async function hash(value) {
  return hex(new Uint8Array(await crypto.subtle.digest('SHA-256', encoder.encode(value))));
}

// Titel und Text sind feste Zeichenketten aus diesem Modul, keine Benutzereingaben.
function page(title, detail, status = 200) {
  const html = `<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>Sign in · Discord</title><style>body{margin:0;background:#0b0d10;color:#f5f7fa;font:16px system-ui;min-height:100vh;display:grid;place-items:center}.card{max-width:480px;margin:32px;padding:48px;border:1px solid #ffffff1a;border-radius:8px;background:#14171c}.label{letter-spacing:3px;font-size:12px;color:#8c939f}h1{font-size:28px}p{color:#a4acba;line-height:1.7}</style><main class="card"><div class="label">SIGN IN</div><h1>${title}</h1><p>${detail}</p></main></html>`;
  return new Response(html, { status, headers: { ...headers, 'Content-Type': 'text/html; charset=utf-8' } });
}

export class OAuthSession extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    this.session = new SessionState(this.ctx.storage.kv);
  }
  async initialize(tokenHash, expires) {
    const ok = this.session.initialize(tokenHash, expires);
    if (ok) await this.ctx.storage.setAlarm(expires);
    return ok;
  }
  browser(nonceHash) {
    return this.session.browser(nonceHash, Date.now());
  }
  claim(nonceHash) {
    return this.session.claim(nonceHash, Date.now());
  }
  complete(profile) {
    return this.session.complete(profile, Date.now());
  }
  fail() {
    this.session.fail();
  }
  poll(tokenHash) {
    return this.session.poll(tokenHash, Date.now());
  }
  // Ratenbegrenzung je Absender: zehn neue Sitzungen pro Minute.
  async rate() {
    const now = Date.now();
    let bucket = this.ctx.storage.kv.get('rate');
    if (!bucket || bucket.end < now) bucket = { end: now + 60000, count: 0 };
    bucket.count++;
    this.ctx.storage.kv.put('rate', bucket);
    await this.ctx.storage.setAlarm(bucket.end + 60000);
    return bucket.count <= 10;
  }
  async alarm() {
    await this.ctx.storage.deleteAll();
  }
}

function session(env, id) {
  return env.SESSIONS.get(env.SESSIONS.idFromName('session:' + id));
}

// Liest höchstens max Bytes und wertet sie als JSON aus.
async function boundedJson(source, max) {
  if (Number(source.headers.get('Content-Length')) > max) throw new Error('size');
  if (!source.body) throw new Error('empty');
  const reader = source.body.getReader();
  const chunks = [];
  let total = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    total += value.byteLength;
    if (total > max) {
      await reader.cancel();
      throw new Error('size');
    }
    chunks.push(value);
  }
  const data = new Uint8Array(total);
  let offset = 0;
  for (const chunk of chunks) {
    data.set(chunk, offset);
    offset += chunk.byteLength;
  }
  return JSON.parse(new TextDecoder().decode(data));
}

const discordForm = (fields) => ({
  method: 'POST',
  headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
  body: new URLSearchParams(fields),
});

async function start(request, env, origin) {
  const ip = request.headers.get('CF-Connecting-IP') || 'unknown';
  const limiter = env.SESSIONS.get(env.SESSIONS.idFromName('rate:' + (await hash(ip))));
  if (!(await limiter.rate())) return json({ error: 'rate_limited' }, 429);
  const sessionId = random();
  const pollToken = random();
  await session(env, sessionId).initialize(await hash(pollToken), Date.now() + TTL_MS);
  return json({ sessionId, pollToken, authorizationUrl: origin + '/auth/authorize?state=' + sessionId, expiresIn: TTL_MS / 1000, pollInterval: 2 }, 201);
}

async function authorize(url, env, origin) {
  const id = url.searchParams.get('state') || '';
  if (!ID.test(id)) return page('Invalid request', 'Start a new sign-in from the application.', 400);
  const nonce = random();
  if (!(await session(env, id).browser(await hash(nonce)))) return page('Sign-in expired', 'Start a new sign-in from the application.', 410);
  const target = new URL('https://discord.com/oauth2/authorize');
  target.search = new URLSearchParams({
    client_id: env.DISCORD_CLIENT_ID,
    response_type: 'code',
    scope: 'identify',
    redirect_uri: origin + '/auth/callback',
    state: id,
    prompt: 'consent',
  }).toString();
  return new Response(null, {
    status: 302,
    headers: { ...headers, Location: target.toString(), 'Set-Cookie': `__Host-external-oauth=${nonce}; Path=/; Max-Age=600; Secure; HttpOnly; SameSite=Lax` },
  });
}

async function poll(request, env) {
  if (!request.headers.get('content-type')?.startsWith('application/json')) return json({ error: 'json_required' }, 415);
  const data = await boundedJson(request, 2048);
  if (!data || !ID.test(data.sessionId || '') || !ID.test(data.pollToken || '')) return json({ error: 'invalid_request' }, 400);
  const result = await session(env, data.sessionId).poll(await hash(data.pollToken));
  return json(result, result.status === 'forbidden' ? 403 : result.status === 'expired' || result.status === 'consumed' ? 410 : 200);
}

async function callback(request, url, env, origin) {
  const id = url.searchParams.get('state') || '';
  const code = url.searchParams.get('code');
  const nonce = request.headers.get('cookie')?.match(/(?:^|;\s*)__Host-external-oauth=([a-f0-9]{64})(?:;|$)/)?.[1];
  if (!ID.test(id) || !nonce) return page('Sign-in could not be verified', 'Restart the sign-in from the application.', 400);
  const stub = session(env, id);
  if (!(await stub.claim(await hash(nonce)))) return page('Sign-in expired or already used', 'Restart the sign-in from the application.', 410);
  if (!code || code.length > 2048 || url.searchParams.has('error')) {
    await stub.fail();
    return page('Sign-in cancelled', 'Return to the application to try again.', 400);
  }
  const credentials = { client_id: env.DISCORD_CLIENT_ID, client_secret: env.DISCORD_CLIENT_SECRET };
  let token;
  try {
    const exchanged = await fetch('https://discord.com/api/oauth2/token', {
      ...discordForm({ ...credentials, grant_type: 'authorization_code', code, redirect_uri: origin + '/auth/callback' }),
      signal: AbortSignal.timeout(10000),
    });
    if (!exchanged.ok) throw new Error('exchange');
    token = await boundedJson(exchanged, 16384);
    if (typeof token.access_token !== 'string' || !token.access_token || token.access_token.length > 4096) throw new Error('token');
    const me = await fetch('https://discord.com/api/v10/users/@me', { headers: { Authorization: 'Bearer ' + token.access_token }, signal: AbortSignal.timeout(10000) });
    if (!me.ok) throw new Error('identity');
    const user = await boundedJson(me, 16384);
    if (!/^\d{16,22}$/.test(user.id) || typeof user.username !== 'string' || !user.username) throw new Error('identity');
    const avatarUrl = /^[a-f0-9_]{1,80}$/.test(user.avatar || '') ? `https://cdn.discordapp.com/avatars/${user.id}/${user.avatar}.png?size=128` : '';
    const username = user.username.slice(0, 80);
    const profile = { id: user.id, username, displayName: typeof user.global_name === 'string' && user.global_name ? user.global_name.slice(0, 80) : username, avatarUrl };
    if (!(await stub.complete(profile))) return page('Sign-in expired', 'Restart the sign-in from the application.', 410);
    return page('You are signed in.', 'Return to the application. It picks up your profile automatically. You can close this tab.');
  } catch {
    await stub.fail();
    return page('Sign-in could not be completed', 'Discord did not return a verified profile. Return to the application and try again.', 502);
  } finally {
    // Das Discord-Token wird nur für das Profil gebraucht und danach widerrufen.
    if (token?.access_token) {
      try {
        await fetch('https://discord.com/api/oauth2/token/revoke', {
          ...discordForm({ ...credentials, token: token.access_token, token_type_hint: 'access_token' }),
          signal: AbortSignal.timeout(5000),
        });
      } catch {}
    }
  }
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    const origin = env.PUBLIC_ORIGIN;
    try {
      if (!origin || url.origin !== origin) return json({ error: 'invalid_origin' }, 400);
      const configured = !!env.DISCORD_CLIENT_SECRET && /^\d{16,22}$/.test(env.DISCORD_CLIENT_ID || '');
      const route = request.method + ' ' + url.pathname;
      if (route === 'GET /auth/health') return json({ service: 'auth-worker', configured, clientId: env.DISCORD_CLIENT_ID || '', callbackUrl: origin + '/auth/callback' });
      const known = ['/auth/start', '/auth/authorize', '/auth/callback', '/auth/poll'];
      if (!known.includes(url.pathname)) return json({ error: 'not_found' }, 404);
      if (!configured) return json({ error: 'discord_not_configured', message: 'Discord client ID or client secret is not configured on the sign-in service.' }, 503);
      if (route === 'POST /auth/start') return await start(request, env, origin);
      if (route === 'GET /auth/authorize') return await authorize(url, env, origin);
      if (route === 'POST /auth/poll') return await poll(request, env);
      if (route === 'GET /auth/callback') return await callback(request, url, env, origin);
      return json({ error: 'method_not_allowed' }, 405);
    } catch {
      return json({ error: 'request_failed', message: 'The sign-in request could not be completed.' }, 400);
    }
  },
};
