// Eigene Icons auf einem 24er-Raster, Strich 1,75 mit runden Enden. Farbe folgt currentColor.

const PATHS = {
    players: '<circle cx="12" cy="9.2" r="2.8"/><path d="M7.5 18.5c0-3.2 2-4.5 4.5-4.5s4.5 1.3 4.5 4.5M3 6.5V3h3.5M17.5 3H21v3.5M21 17.5V21h-3.5M6.5 21H3v-3.5"/>',
    infected: '<circle cx="12" cy="12" r="4.6"/><path d="M12 16.6v2.8M8.02 14.3l-2.43 1.4M8.02 9.7 5.59 8.3M12 7.4V4.6M15.98 9.7l2.43-1.4M15.98 14.3l2.43 1.4"/><g fill="currentColor" stroke="none"><circle cx="12" cy="20.5" r="1.1"/><circle cx="4.64" cy="16.25" r="1.1"/><circle cx="4.64" cy="7.75" r="1.1"/><circle cx="12" cy="3.5" r="1.1"/><circle cx="19.36" cy="7.75" r="1.1"/><circle cx="19.36" cy="16.25" r="1.1"/><circle cx="10.6" cy="11" r=".8"/><circle cx="13.5" cy="13.2" r=".8"/></g>',
    loot: '<path d="M3 5.5h18v4H3zM4.5 9.5v10h15v-10M10 13.5h4"/>',
    world: '<circle cx="12" cy="12" r="8.5"/><path d="M3.5 12h17M12 3.5c-4 3.5-4 13.5 0 17M12 3.5c4 3.5 4 13.5 0 17"/>',
    aim: '<circle cx="12" cy="12" r="7.5"/><path d="M12 2.5V8M12 16v5.5M2.5 12H8M16 12h5.5"/><circle cx="12" cy="12" r=".9" fill="currentColor" stroke="none"/>',
    radar: '<circle cx="12" cy="12" r="8.5"/><circle cx="12" cy="12" r="4.5"/><path d="M12 12l6-6"/><circle cx="16.6" cy="15.2" r="1" fill="currentColor" stroke="none"/>',
    misc: '<rect x="4" y="4" width="6" height="6" rx="1.4"/><rect x="14" y="4" width="6" height="6" rx="1.4"/><rect x="4" y="14" width="6" height="6" rx="1.4"/><rect x="14" y="14" width="6" height="6" rx="1.4" fill="currentColor"/>',
    config: '<path d="M4 7h7M15 7h5M4 12h3M11 12h9M4 17h9M17 17h3"/><circle cx="13" cy="7" r="2"/><circle cx="9" cy="12" r="2"/><circle cx="15" cy="17" r="2"/>',
    search: '<circle cx="11" cy="11" r="6.5"/><path d="M16 16l4.5 4.5"/>',
    chevron: '<path d="M6 9l6 6 6-6"/>',
    check: '<path d="M5 12.5l4.5 4.5L19 7"/>',
    close: '<path d="M6 6l12 12M18 6L6 18"/>',
    plus: '<path d="M12 5v14M5 12h14"/>',
    save: '<path d="M4.5 4.5h12l3 3v12h-15zM8 4.5V9h7V4.5M8 19.5V14h8v5.5"/>',
    folder: '<path d="M3.5 6.5h6l2 2.5h9v10h-17z"/>',
    pencil: '<path d="M4.5 19.5l1-4.5L16 4.5l3.5 3.5L9 18.5zM14 6.5l3.5 3.5"/>',
    copy: '<rect x="8.5" y="8.5" width="11" height="11" rx="1.5"/><path d="M15.5 8.5v-4h-11v11h4"/>',
    trash: '<path d="M4.5 7h15M9.5 7V4.5h5V7M6.5 7l1 12.5h9l1-12.5M10 10.5v6M14 10.5v6"/>',
    import: '<path d="M12 4v10.5M7.5 10.5l4.5 4.5 4.5-4.5M4.5 19.5h15"/>',
    export: '<path d="M12 15V4.5M7.5 8.5 12 4l4.5 4.5M4.5 19.5h15"/>',
    center: '<circle cx="12" cy="12" r="3"/><path d="M12 3v4M12 17v4M3 12h4M17 12h4"/>',
    hide: '<path d="M4 4l16 16M9.9 5.4A9.6 9.6 0 0 1 12 5.2c5 0 8.5 4.5 9.5 6.8a12.6 12.6 0 0 1-2.6 3.6M6.3 7.3A12.4 12.4 0 0 0 2.5 12c1 2.3 4.5 6.8 9.5 6.8 1.3 0 2.5-.3 3.6-.8M9.8 9.9a3 3 0 0 0 4.3 4.2"/>',
    drag: '<g fill="currentColor" stroke="none"><circle cx="9" cy="6" r="1.3"/><circle cx="15" cy="6" r="1.3"/><circle cx="9" cy="12" r="1.3"/><circle cx="15" cy="12" r="1.3"/><circle cx="9" cy="18" r="1.3"/><circle cx="15" cy="18" r="1.3"/></g>',
    power: '<path d="M12 3.5v8M6.8 6.8a7.5 7.5 0 1 0 10.4 0"/>',
    lock: '<rect x="5" y="10.5" width="14" height="10" rx="2"/><path d="M8.5 10.5V7.5a3.5 3.5 0 0 1 7 0v3"/>',
    key: '<rect x="3" y="6.5" width="18" height="11" rx="2"/><path d="M7 10.5h.01M10.5 10.5h.01M14 10.5h.01M17.5 10.5h.01M8 14h8"/>',
};

export function icon(name, size = 20) {
    return `<svg class="icon" width="${size}" height="${size}" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">${PATHS[name] ?? ''}</svg>`;
}

// Nexus-Logo, nachgezeichnet auf dem 64er-Raster der Vorlage. Die Zickzack-Linie trägt die Akzentfarbe.
export function logo(size = 30) {
    return `<svg width="${size}" height="${size}" viewBox="0 0 64 64" aria-hidden="true">
<path class="logo-ink" fill="none" stroke="currentColor" stroke-width="4" stroke-linejoin="miter" d="M12.83 5H59v45.2L50.2 59H5V12.83z"/>
<path class="logo-ink" fill="currentColor" d="M17 8.3 23 15.8V47H17ZM23 15.8 47 47.8V55L23 25.5ZM41 17H47V47.8L41 39.8Z"/>
<path class="logo-line" fill="none" stroke="var(--accent)" stroke-width="3.8" d="M7 40.200 25.800 28.800l10.500 5L47 26l11 7.300"/>
</svg>`;
}

// Flaggen als SVG: Windows zeichnet Flaggen-Emoji nur als Buchstaben. Farben gehören zur Flagge, nicht zum Theme.
export function flag(code) {
    const body = code === 'de'
        ? '<rect width="20" height="14" fill="#FFCE00"/><rect width="20" height="9.33" fill="#DD0000"/><rect width="20" height="4.67" fill="#000"/>'
        : '<rect width="20" height="14" fill="#F2F2F2"/><path d="M0 0h20v2H0zM0 4h20v2H0zM0 8h20v2H0zM0 12h20v2H0z" fill="#B22234"/><rect width="9" height="8" fill="#3C3B6E"/>'
            + '<g fill="#fff"><circle cx="2" cy="2" r=".55"/><circle cx="4.5" cy="2" r=".55"/><circle cx="7" cy="2" r=".55"/><circle cx="3.25" cy="4" r=".55"/><circle cx="5.75" cy="4" r=".55"/>'
            + '<circle cx="2" cy="6" r=".55"/><circle cx="4.5" cy="6" r=".55"/><circle cx="7" cy="6" r=".55"/></g>';
    return `<svg class="flag" viewBox="0 0 20 14" aria-hidden="true">${body}</svg>`;
}
