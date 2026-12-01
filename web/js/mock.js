// Platzhalter für den Host, wenn die Oberfläche im Browser läuft: Beispieldaten und Slot-Verwaltung im Speicher.

export async function createMock(receive) {
    const defaults = await (await fetch('dev/defaults.json')).json();
    const stamp = () => new Date().toISOString().slice(0, 16).replace('T', ' ');
    let slots = [
        { name: 'Standard', modified: '2026-12-01 09:50', schema: 4, status: 'SlotValid', size: '2,4 KB' },
        { name: 'Kompetitiv', modified: '2026-11-28 14:02', schema: 4, status: 'SlotValid', size: '2,4 KB' },
        { name: 'Alt (v2)', modified: '2026-08-03 21:17', schema: 2, status: 'SlotOld', size: '0,9 KB' },
        { name: 'Defekt', modified: '2026-07-19 08:41', schema: 0, status: 'SlotBroken', size: '0,1 KB' },
    ];
    const profiles = new Map();
    let active = 'Standard';
    const notice = (text, tone = 'ok', detail = '') => receive({ type: 'notice', text, tone, detail });
    const pushSlots = () => receive({ type: 'slots', slots: structuredClone(slots), activeSlot: active });

    return (message) => {
        if (message.type === 'ready') {
            receive({
                type: 'init', profile: defaults.profile, prefs: { ...defaults.prefs, activeSlot: active, blurStrength: 0.6 }, slots: structuredClone(slots), activeSlot: active,
                user: { name: 'Operator 01', initials: 'KR', id: '4F2A-9C1E', role: 'RoleAdmin', since: '2026-02-14' },
                stats: [['StatSessions', '142'], ['StatPlaytime', '318,4 h'], ['StatLastSession', '2 h 14 min'], ['StatConfigs', String(slots.length)], ['StatLastChange', '2026-11-28 14:02'], ['StatVersion', '0.9.3']],
                system: { adapter: 'Chromium (Browser-Vorschau)', frameMs: 1.2, version: '0.9.3', maps: ['Chernarus+', 'Livonia', 'Sakhal', 'Namalsk', 'Deer Isle', 'Esseker', 'Takistan', 'Banov'] },
            });
        } else if (message.type === 'slot') {
            const slot = slots.find((s) => s.name === message.name);
            switch (message.action) {
                case 'save':
                case 'saveAs':
                    profiles.set(message.name, message.profile);
                    if (slot) Object.assign(slot, { modified: stamp(), schema: 4, status: 'SlotValid' });
                    else slots.push({ name: message.name, modified: stamp(), schema: 4, status: 'SlotValid', size: '2,4 KB' });
                    active = message.name;
                    pushSlots();
                    receive({ type: 'saved' });
                    notice('NoticeSaved');
                    break;
                case 'load':
                    if (!slot || slot.status === 'SlotBroken') return notice('NoticeCorrupt', 'warn', message.name);
                    active = message.name;
                    receive({ type: 'profile', profile: profiles.get(message.name) ?? defaults.profile, slot: active });
                    pushSlots();
                    notice(slot.status === 'SlotOld' ? 'NoticeMigrated' : 'NoticeLoaded');
                    break;
                case 'rename':
                    if (slot) slot.name = message.to;
                    if (active === message.name) active = message.to;
                    pushSlots();
                    notice('NoticeRenamed');
                    break;
                case 'duplicate':
                    if (slot) slots.push({ ...slot, name: message.to, modified: stamp() });
                    pushSlots();
                    notice('NoticeDuplicated');
                    break;
                case 'delete':
                    slots = slots.filter((s) => s.name !== message.name);
                    if (active === message.name) active = '';
                    pushSlots();
                    notice('NoticeDeleted');
                    break;
                default:
                    break;
            }
        } else if (message.type === 'import') {
            notice('NoticeImported');
        } else if (message.type === 'export') {
            notice('NoticeExported');
        }
    };
}
