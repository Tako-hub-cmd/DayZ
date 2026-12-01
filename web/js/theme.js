// Akzentfarbe und Darstellungsoptionen als CSS-Variablen und Klassen am Wurzelelement.

export const ACCENT_PRESETS = [
    { id: 'AccentNeonRed', color: '#FF3355' },
    { id: 'AccentBlood', color: '#E8263F' },
    { id: 'AccentLogo', color: '#CE422B' },
    { id: 'AccentMagenta', color: '#FF2BD6' },
    { id: 'AccentViolet', color: '#9D6BFF' },
    { id: 'AccentCyan', color: '#00E5FF' },
    { id: 'AccentToxic', color: '#7CFF3A' },
    { id: 'AccentAmber', color: '#FFB020' },
];

const SURFACE = '#0E0E12';

const parse = (hex) => [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16));
const format = (rgb) => '#' + rgb.map((v) => Math.round(v).toString(16).padStart(2, '0')).join('').toUpperCase();
const mix = (a, b, k) => a.map((v, i) => v + (b[i] - v) * k);

function luminance(rgb) {
    const [r, g, b] = rgb.map((v) => v / 255).map((u) => (u <= 0.03928 ? u / 12.92 : ((u + 0.055) / 1.055) ** 2.4));
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

export function contrast(a, b) {
    const la = luminance(parse(a)), lb = luminance(parse(b));
    return (Math.max(la, lb) + 0.05) / (Math.min(la, lb) + 0.05);
}

// Hellt einen zu dunklen Akzent auf (3:1 gegen die Fläche) und wählt die lesbare Schriftfarbe darauf (4,5:1).
export function resolveAccent(input) {
    let rgb = /^#[0-9a-f]{6}$/i.test(input ?? '') ? parse(input) : parse(ACCENT_PRESETS[0].color);
    for (let i = 0; i < 48 && contrast(format(rgb), SURFACE) < 3; ++i) rgb = mix(rgb, [255, 255, 255], 0.08);
    const accent = format(rgb);
    const onAccent = contrast('#07070A', accent) >= 4.5 ? '#07070A' : contrast('#FFFFFF', accent) >= 4.5 ? '#FFFFFF' : '#000000';
    return { accent, onAccent, rgb: rgb.map(Math.round) };
}

export function applyTheme(prefs) {
    const root = document.documentElement;
    const { accent, onAccent, rgb } = resolveAccent(prefs.accentColor);
    root.style.setProperty('--accent', accent);
    root.style.setProperty('--accent-rgb', rgb.join(' '));
    root.style.setProperty('--on-accent', onAccent);
    root.style.setProperty('--glow', String(prefs.highContrast ? 0 : Math.min(1, Math.max(0, prefs.glowIntensity ?? 0.25))));
    root.style.setProperty('--blur', `${Math.round((prefs.highContrast ? 0 : (prefs.blurStrength ?? 0.6)) * 26)}px`);
    root.style.setProperty('--glass', String(Math.min(1, Math.max(0.5, prefs.glassOpacity ?? 0.86))));
    root.classList.toggle('reduce-motion', Boolean(prefs.reduceMotion));
    root.classList.toggle('high-contrast', Boolean(prefs.highContrast));
    const scale = [0, 1, 1.25, 1.5][prefs.scale ?? 0] || 0;
    root.style.setProperty('--ui-scale', String(scale || 1));
}
