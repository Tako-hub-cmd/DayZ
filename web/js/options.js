// Welche Einstellung in welchem Tab und welcher Karte steht. Pfade zeigen in das Profil-JSON des Hosts
// (store 'profile') bzw. in die Einstellungen (store 'prefs').

const toggle = (label, path, extra = {}) => ({ kind: 'toggle', label, path, ...extra });
const colorToggle = (label, path, color) => ({ kind: 'toggle', label, path, color });
const slider = (label, path, min, max, step, unit = '', extra = {}) => ({ kind: 'slider', label, path, min, max, step, unit, decimals: 0, ...extra });
const dropdown = (label, path, items, extra = {}) => ({ kind: 'dropdown', label, path, items, ...extra });
const key = (label, path, extra = {}) => ({ kind: 'key', label, path, ...extra });

const CORNERS = ['CornerSquare', 'CornerRound', 'CornerBracket'];

const boxRows = (section) => {
    const dep = `${section}.boxes`;
    return [
        toggle('Boxes', dep),
        toggle('Filled', `${section}.filled`, { dep, indent: 1 }),
        dropdown('CornerStyle', `${section}.corner`, CORNERS, { dep, indent: 1 }),
        slider('LineWidth', `${section}.lineWidth`, 1, 4, 1, 'px', { dep, indent: 1, hintAtMin: 'LineWidthHint' }),
        slider('FillOpacity', `${section}.fillOpacity`, 0, 100, 1, '%', { dep, indent: 1 }),
        { kind: 'color', label: 'Color', path: `${section}.color`, dep, indent: 1 },
    ];
};

const prefs = (row) => ({ ...row, store: 'prefs' });

export const TABS = [
    {
        id: 'players', name: 'TabPlayers', preview: null, columns: 3,
        cards: [
            { title: 'CardBoxes', group: 'GroupBoxes', col: 0, rows: boxRows('players') },
            { title: 'CardAccuracy', group: 'GroupAccuracy', col: 2, rows: [
                toggle('LineOfSight', 'players.lineOfSight'), toggle('AliveOnly', 'players.aliveOnly'), toggle('ArmedOnly', 'players.armedOnly'),
                colorToggle('TeamMark', 'players.teamMark', 'players.teamColor'),
            ] },
            { title: 'CardElements', group: 'GroupElements', col: 1, rows: [
                colorToggle('Skeleton', 'players.skeleton', 'players.skeletonColor'), colorToggle('Name', 'players.name', 'players.nameColor'),
                colorToggle('HealthBar', 'players.health', 'players.healthColor'), colorToggle('WeaponInHand', 'players.weapon', 'players.weaponColor'),
                colorToggle('DistanceLabel', 'players.distanceLabel', 'players.distanceColor'), colorToggle('HeadDot', 'players.headDot', 'players.headDotColor'),
                colorToggle('SnapLines', 'players.snaplines', 'players.snapColor'),
            ] },
        ],
    },
    {
        id: 'infected', name: 'TabInfected', preview: null, columns: 3,
        cards: [
            { title: 'CardBoxes', group: 'GroupBoxes', col: 0, rows: boxRows('infected') },
            { title: 'CardElements', group: 'GroupElements', col: 1, rows: [
                colorToggle('Skeleton', 'infected.skeleton', 'infected.skeletonColor'), colorToggle('TypeLabel', 'infected.typeLabel', 'infected.typeColor'),
                colorToggle('HealthBar', 'infected.health', 'infected.healthColor'),
            ] },
            { title: 'CardFilter', group: 'GroupFilter', col: 2, rows: [
                { kind: 'chips', label: 'InfectedType', path: 'infected.types', items: ['TypeNormal', 'TypeRunner', 'TypeBrute', 'TypeScreamer'] },
                toggle('AggressiveOnly', 'infected.aggressiveOnly'), slider('CountLimit', 'infected.limit', 1, 200, 1),
            ] },
        ],
    },
    {
        id: 'loot', name: 'TabLoot', preview: 'items', columns: 2,
        cards: [
            { title: 'CardCategories', group: 'GroupCategories', col: 0, rows: [
                { kind: 'master', label: 'AllCategories', path: 'loot.categories' },
                { kind: 'chips', label: 'Categories', path: 'loot.categories', counts: true, stacked: true,
                  items: ['CatWeapons', 'CatAmmo', 'CatMedical', 'CatFood', 'CatTools', 'CatClothing', 'CatBackpack', 'CatVehicle'] },
            ] },
            { title: 'CardFilter', group: 'GroupFilter', col: 0, rows: [
                { kind: 'text', label: 'LootSearch', path: 'loot.filter', placeholder: 'LootSearchPlaceholder', hint: 'LootSearchHint', maxLength: 63 },
                slider('MaxHits', 'loot.maxHits', 10, 500, 10),
            ] },
            { title: 'CardQuality', group: 'GroupQuality', col: 1, rows: [
                { kind: 'segments', label: 'MinTier', path: 'loot.minTier', values: [1, 2, 3, 4, 5] },
                toggle('ConditionOnly', 'loot.conditionOnly', { hint: 'ConditionHint' }), slider('MinValue', 'loot.minValue', 0, 1000, 10),
            ] },
            { title: 'CardDisplay', group: 'GroupDisplay', col: 1, rows: [
                toggle('ShowDistance', 'loot.showDistance'), toggle('Name', 'loot.name'), toggle('Containers', 'loot.containers'), toggle('Corpses', 'loot.corpses'),
            ] },
        ],
    },
    {
        id: 'world', name: 'TabWorld', preview: 'scene', columns: 2,
        cards: [
            { title: 'CardEnvironment', group: 'GroupEnvironment', col: 0, rows: [
                toggle('Grass', 'world.grass'), slider('TimeOfDay', 'world.timeOfDay', 0, 24, 0.5, 'h', { decimals: 1 }),
                dropdown('Weather', 'world.weather', ['WeatherClear', 'WeatherCloudy', 'WeatherRain', 'WeatherStorm']), slider('Fog', 'world.fog', 0, 100, 1, '%'),
            ] },
            { title: 'CardCamera', group: 'GroupCamera', col: 0, rows: [
                toggle('Freecam', 'world.freecam', { hint: 'FreecamHint' }), slider('ViewDistance', 'world.viewDistance', 500, 5000, 100, 'm'), slider('Fov', 'world.fov', 60, 120, 1, '°'),
            ] },
            { title: 'CardObjects', group: 'GroupObjects', col: 1, rows: [
                toggle('Vehicles', 'world.vehicles'), toggle('Animals', 'world.animals'), toggle('Corpses', 'world.corpses'),
                toggle('Containers', 'world.containers'), toggle('Doors', 'world.doors'), toggle('Bases', 'world.bases'),
            ] },
        ],
    },
    {
        id: 'aim', name: 'TabAim', preview: null, columns: 3,
        cards: [
            { title: 'CardAimGeneral', group: 'GroupAimGeneral', col: 0, rows: [
                toggle('AimActive', 'aim.enabled'), key('AimKey', 'aim.key'), dropdown('AimMode', 'aim.mode', ['AimModeHold', 'AimModeToggle']),
                slider('FovRadius', 'aim.fovRadius', 20, 600, 10, 'px'), toggle('DrawFov', 'aim.drawFov'),
            ] },
            { title: 'CardMovement', group: 'GroupMovement', col: 2, rows: [
                slider('Smoothing', 'aim.smoothing', 1, 10, 0.1, '', { decimals: 1 }), slider('DeadZone', 'aim.deadZone', 0, 40, 1, 'px'),
                slider('Delay', 'aim.delay', 0, 300, 10, 'ms'), slider('Jitter', 'aim.jitter', 0, 8, 0.5, 'px', { decimals: 1 }),
                dropdown('Curve', 'aim.curve', ['CurveLinear', 'CurveEaseOut', 'CurveBezier']),
            ] },
            { title: 'CardAimTarget', group: 'GroupAimTarget', col: 1, rows: [
                dropdown('Bone', 'aim.bone', ['BoneHead', 'BoneNeck', 'BoneChest', 'BonePelvis']), toggle('LeadTarget', 'aim.leadTarget'),
                toggle('BulletDrop', 'aim.bulletDrop'), toggle('FlightTime', 'aim.flightTime'), toggle('ForceLos', 'aim.forceLos'),
                dropdown('Priority', 'aim.priority', ['PriorityCenter', 'PriorityNearest', 'PriorityLeastHp']), toggle('LockTarget', 'aim.lockTarget'),
                toggle('OnInfected', 'aim.onInfected'), slider('MaxDistance', 'aim.maxDistance', 50, 1000, 50, 'm'),
            ] },
        ],
    },
    {
        id: 'radar', name: 'TabRadar', preview: 'radar', columns: 2,
        cards: [
            { title: 'CardMap', group: 'GroupMap', col: 0, rows: [
                { kind: 'dropdown', label: 'Map', path: 'radar.map', source: 'maps' }, slider('Zoom', 'radar.zoom', 50, 1200, 10, 'm'),
                toggle('Rotate', 'radar.rotate'), toggle('AltitudeIndicator', 'radar.altitude'), slider('BackgroundOpacity', 'radar.background', 0, 100, 1, '%'),
            ] },
            { title: 'CardBlips', group: 'GroupBlips', col: 1, rows: [
                colorToggle('Players', 'radar.players', 'radar.playerColor'), colorToggle('Infected', 'radar.infected', 'radar.infectedColor'),
                colorToggle('Loot', 'radar.loot', 'radar.lootColor'), colorToggle('Vehicles', 'radar.vehicles', 'radar.vehicleColor'),
            ] },
        ],
    },
    {
        id: 'misc', name: 'TabMisc', preview: null, columns: 3,
        cards: [
            { title: 'CardOverlay', group: 'GroupOverlay', col: 0, rows: [
                key('OverlayToggle', 'overlayKey'), key('QuitKey', 'quitKey'), key('ClickThrough', 'clickThroughKey'), key('PanicKey', 'panicKey'),
                { kind: 'number', label: 'Monitor', path: 'monitor', min: 0, max: 7, step: 1 },
            ].map(prefs) },
            { title: 'CardAnzeige', group: 'GroupAnzeige', col: 0, rows: [
                toggle('StatsOverlay', 'statsOverlay'), toggle('EntityCounter', 'entityCounter'), toggle('DebugView', 'debugView'), toggle('Notifications', 'notifications'),
            ].map(prefs) },
            { title: 'CardAppearance', group: 'GroupAppearance', col: 1, rows: [
                { kind: 'accent', label: 'AccentColor', path: 'accentColor' }, toggle('Particles', 'particles'),
                slider('GlowIntensity', 'glowIntensity', 0, 100, 5, '%', { scale: 100 }), slider('BlurStrength', 'blurStrength', 0, 100, 5, '%', { scale: 100 }),
                slider('GlassOpacity', 'glassOpacity', 50, 100, 5, '%', { scale: 100 }),
            ].map(prefs) },
            { title: 'CardHotkeys', group: 'GroupHotkeys', col: 1, rows: [
                key('HotkeySearch', 'hotkeys.0'), key('HotkeyNext', 'hotkeys.1'), key('HotkeyPrev', 'hotkeys.2'), key('HotkeyMotion', 'hotkeys.3'),
            ].map(prefs) },
            { title: 'CardSettings', group: 'GroupSettings', col: 2, rows: [
                dropdown('Language', 'language', ['Deutsch', 'English'], { literal: true }),
                dropdown('Scaling', 'scale', ['ScaleAuto', '100 %', '125 %', '150 %'], { literalFrom: 1 }),
                toggle('ReduceMotion', 'reduceMotion', { hint: 'ReduceMotionHint' }), toggle('HighContrast', 'highContrast'),
                dropdown('Backend', 'backend', ['Direct3D 11', 'Direct3D 12'], { literal: true }),
                { kind: 'number', label: 'FrameLimit', path: 'fpsLimit', min: 30, max: 240, step: 10, unit: 'fps' },
            ].map(prefs) },
        ],
    },
    { id: 'config', name: 'TabConfig', preview: 'slot', columns: 2, custom: 'config', cards: [] },
];

// Zeilen des Tabs Konfiguration für die Suche (der Tab wird von Hand aufgebaut).
export const CONFIG_SEARCH = [
    { label: 'SaveAsNew', group: 'GroupSlots' }, { label: 'Load', group: 'GroupSlots' }, { label: 'Rename', group: 'GroupSlots' },
    { label: 'Duplicate', group: 'GroupSlots' }, { label: 'Delete', group: 'GroupSlots' }, { label: 'OpenProfile', group: 'GroupFile' }, { label: 'Export', group: 'GroupFile' },
];

export const rowKey = (row) => (row.store === 'prefs' ? row.path : row.path);
