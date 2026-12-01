// Discord OAuth login via the cherno-auth worker at /auth/*.
// Profile is kept in localStorage so the login screen is skipped on reload.

const STORAGE_KEY = 'nexus_discord_profile';
const POLL_MS = 2000;
const TIMEOUT_MS = 600_000;

export function getStoredProfile() {
    try {
        const raw = localStorage.getItem(STORAGE_KEY);
        if (!raw) return null;
        const p = JSON.parse(raw);
        return p && typeof p.id === 'string' ? p : null;
    } catch { return null; }
}

export function storeProfile(profile) {
    try { localStorage.setItem(STORAGE_KEY, JSON.stringify(profile)); } catch {}
}

export function clearProfile() {
    try { localStorage.removeItem(STORAGE_KEY); } catch {}
}

// Opens Discord in a popup, polls /auth/poll until complete.
// onStatus(status) is called on each poll ('pending'|'complete'|'denied'|'expired').
// Resolves with the profile object on success, or null on failure/cancel.
export async function loginWithDiscord(onStatus) {
    let res;
    try {
        res = await fetch('/auth/start', { method: 'POST' });
    } catch {
        throw new Error('network');
    }
    if (res.status === 429) throw new Error('rate_limited');
    if (!res.ok) throw new Error('auth_start_failed');

    const { sessionId, pollToken, authorizationUrl } = await res.json();

    const popup = window.open(
        authorizationUrl,
        'discord-login',
        'width=480,height=720,menubar=no,toolbar=no,location=no,status=no'
    );

    return new Promise((resolve) => {
        let done = false;

        const finish = (profile) => {
            if (done) return;
            done = true;
            clearInterval(timer);
            clearTimeout(deadline);
            try { popup?.close(); } catch {}
            resolve(profile);
        };

        const timer = setInterval(async () => {
            try {
                const r = await fetch('/auth/poll', {
                    method: 'POST',
                    headers: { 'Content-Type': 'application/json' },
                    body: JSON.stringify({ sessionId, pollToken }),
                });
                const data = await r.json();
                onStatus?.(data.status);
                if (data.status === 'complete') finish(data.profile);
                else if (data.status === 'denied' || data.status === 'expired' || r.status === 410) finish(null);
            } catch {}
        }, POLL_MS);

        const deadline = setTimeout(() => finish(null), TIMEOUT_MS);
    });
}
