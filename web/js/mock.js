// Platzhalter für den Host, wenn die Oberfläche im Browser läuft: Beispieldaten und Slot-Verwaltung im Speicher.

const LOOT = [
    ['M4-A1', 0, 4, 184, 'pristine', 820, false, false], ['KA-M', 0, 3, 212, 'worn', 540, false, false], ['SK 59/66', 0, 2, 96, 'damaged', 210, false, false],
    ['Mosin 91/30', 0, 2, 301, 'worn', 260, false, true], ['BK-18', 0, 1, 44, 'ruined', 40, false, false], ['VSD', 0, 5, 640, 'pristine', 990, true, false],
    ['5.56x45 mm (20)', 1, 3, 184, 'pristine', 60, true, false], ['7.62x39 mm (20)', 1, 2, 212, 'worn', 45, false, false], ['7.62x54 mmR (20)', 1, 3, 301, 'worn', 70, false, true],
    ['.308 WIN (20)', 1, 3, 512, 'pristine', 80, true, false], ['9x19 mm (25)', 1, 1, 58, 'damaged', 15, false, false], ['12ga 00 Buck (10)', 1, 1, 77, 'unknown', 12, false, false],
    ['Bandage', 2, 1, 23, 'pristine', 10, false, false], ['Morphine', 2, 3, 141, 'pristine', 120, true, false], ['Saline Bag IV', 2, 2, 141, 'worn', 60, true, false],
    ['Tetracycline', 2, 2, 260, 'pristine', 55, false, false], ['Canned Beans', 3, 1, 31, 'pristine', 8, false, false], ['Rice', 3, 1, 66, 'worn', 14, true, false],
    ['Hatchet', 4, 2, 52, 'worn', 35, false, false], ['Lockpick', 4, 3, 330, 'pristine', 110, true, false], ['Plate Carrier', 5, 4, 420, 'damaged', 480, false, true],
    ['Tactical Helmet', 5, 3, 205, 'worn', 190, false, false], ['Field Backpack', 6, 3, 118, 'pristine', 160, false, false], ['Spark Plug', 7, 2, 96, 'worn', 40, false, false],
].map(([name, category, tier, distance, condition, value, inContainer, onCorpse]) => ({ name, category, tier, distance, condition, value, inContainer, onCorpse }));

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
                system: { adapter: 'Chromium (Browser-Vorschau)', frameMs: 1.2, version: '0.9.3', model: 'character.glb', maps: ['Chernarus+', 'Livonia', 'Sakhal', 'Namalsk', 'Deer Isle', 'Esseker', 'Takistan', 'Banov'], loot: LOOT },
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
