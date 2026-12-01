// Zustand einer Anmeldesitzung. Alle Übergänge sind synchron und laufen innerhalb eines Durable-Object-Aufrufs,
// also atomar: pending -> (Browser gebunden) -> exchanging -> complete -> consumed, oder denied.
export function equalDigest(a, b) {
  if (typeof a !== 'string' || typeof b !== 'string' || a.length !== b.length) return false;
  let diff = 0;
  for (let i = 0; i < a.length; i++) diff |= a.charCodeAt(i) ^ b.charCodeAt(i);
  return diff === 0;
}

export class SessionState {
  // store: synchroner Schlüssel-Wert-Speicher mit get(key) und put(key, value).
  constructor(store) {
    this.store = store;
  }

  initialize(tokenHash, expiresAt) {
    if (this.store.get('session')) return false;
    this.store.put('session', { tokenHash, expiresAt, status: 'pending' });
    return true;
  }

  read(now) {
    const s = this.store.get('session');
    return s && s.expiresAt > now ? s : null;
  }

  // Der erste Browser, der die Anmeldeseite öffnet, bindet die Sitzung an sein Cookie.
  browser(nonceHash, now) {
    const s = this.read(now);
    if (!s || s.status !== 'pending' || s.nonceHash) return false;
    s.nonceHash = nonceHash;
    this.store.put('session', s);
    return true;
  }

  // Rückkehr von Discord: nur derselbe Browser, nur einmal.
  claim(nonceHash, now) {
    const s = this.read(now);
    if (!s || s.status !== 'pending' || !s.nonceHash || !equalDigest(s.nonceHash, nonceHash)) return false;
    s.status = 'exchanging';
    delete s.nonceHash;
    this.store.put('session', s);
    return true;
  }

  complete(profile, now) {
    const s = this.read(now);
    if (!s || s.status !== 'exchanging') return false;
    s.status = 'complete';
    s.profile = profile;
    this.store.put('session', s);
    return true;
  }

  fail() {
    const s = this.store.get('session');
    if (s && s.status === 'exchanging') {
      s.status = 'denied';
      this.store.put('session', s);
    }
  }

  // Die Anwendung holt das Profil genau einmal ab.
  poll(tokenHash, now) {
    const s = this.read(now);
    if (!s) return { status: 'expired' };
    if (!equalDigest(s.tokenHash, tokenHash)) return { status: 'forbidden' };
    if (s.status === 'complete') {
      const result = { status: 'complete', profile: s.profile };
      s.status = 'consumed';
      delete s.profile;
      this.store.put('session', s);
      return result;
    }
    return { status: s.status === 'exchanging' ? 'pending' : s.status };
  }
}
