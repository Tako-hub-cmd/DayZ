// Lädt ein glTF-Binärmodell (.glb): alle Dreiecksnetze in Weltkoordinaten und die Gelenke der Figur.
// Gelenke werden über Knotennamen gefunden ("j_head", aber auch übliche Rig-Namen wie "Head", "Spine3").
// Fehlen sie, werden sie aus der Körperform geschätzt; ein Sockel unter der Figur wird dabei ausgenommen.

const ALIASES = {
    head: ['j_head', 'head'], neck: ['j_neck', 'neck'], chest: ['j_chest', 'spine3', 'spine2', 'upperchest', 'chest'], hips: ['j_hips', 'pelvis', 'hips'],
    l_shoulder: ['j_l_shoulder', 'leftarm', 'l_upperarm', 'leftshoulder'], l_elbow: ['j_l_elbow', 'leftforearm', 'l_forearm'], l_hand: ['j_l_hand', 'lefthand', 'l_hand'],
    r_shoulder: ['j_r_shoulder', 'rightarm', 'r_upperarm', 'rightshoulder'], r_elbow: ['j_r_elbow', 'rightforearm', 'r_forearm'], r_hand: ['j_r_hand', 'righthand', 'r_hand'],
    l_hip: ['j_l_hip', 'leftupleg', 'l_thigh'], l_knee: ['j_l_knee', 'leftleg', 'l_calf'], l_foot: ['j_l_foot', 'leftfoot', 'l_foot'],
    r_hip: ['j_r_hip', 'rightupleg', 'r_thigh'], r_knee: ['j_r_knee', 'rightleg', 'r_calf'], r_foot: ['j_r_foot', 'rightfoot', 'r_foot'],
};
// Höhe der Gelenke als Anteil der Körpergröße (Füße = 0, Scheitel = 1), für Modelle ohne benannte Knochen.
const LEVELS = { head: 0.92, neck: 0.85, chest: 0.72, hips: 0.52, shoulder: 0.8, elbow: 0.62, hand: 0.46, knee: 0.27, foot: 0.03 };

const median = (values) => {
    const sorted = [...values].sort((a, b) => a - b);
    return sorted.length ? sorted[Math.floor(sorted.length / 2)] : 0;
};
const quantile = (values, q) => {
    const sorted = [...values].sort((a, b) => a - b);
    return sorted.length ? sorted[Math.min(sorted.length - 1, Math.floor(q * sorted.length))] : 0;
};

// Steht die Figur auf einem Sockel, ist der untere Teil deutlich breiter als der Körper darüber. Liefert die
// Höhe der Sockeloberkante, sonst die Unterkante des Modells.
function findFloor(p, min, max) {
    const slices = 30, height = max[1] - min[1];
    const box = Array.from({ length: slices }, () => [Infinity, -Infinity, Infinity, -Infinity]);
    for (let i = 0; i < p.length; i += 3) {
        const b = box[Math.min(slices - 1, Math.floor(((p[i + 1] - min[1]) / height) * slices))];
        b[0] = Math.min(b[0], p[i]);
        b[1] = Math.max(b[1], p[i]);
        b[2] = Math.min(b[2], p[i + 2]);
        b[3] = Math.max(b[3], p[i + 2]);
    }
    const area = box.map((b) => (b[1] > b[0] ? (b[1] - b[0]) * (b[3] - b[2]) : 0));
    const bottom = area[0], body = median(area.slice(slices / 2).filter((a) => a > 0));
    if (!(bottom > body * 1.6)) return min[1];
    let top = 0;
    for (let k = 0; k < slices * 0.6; ++k) if (area[k] >= bottom * 0.8) top = k;
    return min[1] + ((top + 1) / slices) * height;
}

// Gelenke aus der Körperform: je Höhe eine Scheibe durch das Netz, daraus Mitte bzw. linke und rechte Seite.
function estimateJoints(p, floor, top) {
    const size = top - floor;
    const slice = (level) => {
        const y = floor + level * size, half = size * 0.02, xs = [], zs = [];
        for (let i = 0; i < p.length; i += 3) {
            if (Math.abs(p[i + 1] - y) > half) continue;
            xs.push(p[i]);
            zs.push(p[i + 2]);
        }
        return { y, xs, zs };
    };
    const centre = (level) => {
        const s = slice(level);
        return [median(s.xs), s.y, median(s.zs)];
    };
    // Außenkanten einer Scheibe, etwas nach innen gerückt (das Gelenk liegt im Arm, nicht auf der Haut).
    const sides = (level, inset) => {
        const s = slice(level), left = quantile(s.xs, 0.95), right = quantile(s.xs, 0.05), z = median(s.zs), pull = (left - right) * inset;
        return [[left - pull, s.y, z], [right + pull, s.y, z]];
    };
    // Zwei Beine: die Scheibe an ihrer Mitte teilen, je Hälfte die Mitte nehmen.
    const legs = (level) => {
        const s = slice(level), mid = (quantile(s.xs, 0.05) + quantile(s.xs, 0.95)) / 2, l = [[], []], r = [[], []];
        s.xs.forEach((x, i) => {
            const side = x >= mid ? l : r;
            side[0].push(x);
            side[1].push(s.zs[i]);
        });
        return [[median(l[0]), s.y, median(l[1])], [median(r[0]), s.y, median(r[1])]];
    };
    const [l_shoulder, r_shoulder] = sides(LEVELS.shoulder, 0.15), [l_elbow, r_elbow] = sides(LEVELS.elbow, 0.1), [l_hand, r_hand] = sides(LEVELS.hand, 0.08);
    const [l_knee, r_knee] = legs(LEVELS.knee), [l_foot, r_foot] = legs(LEVELS.foot), hips = centre(LEVELS.hips);
    const hipWidth = (l_knee[0] - r_knee[0]) / 2;
    return {
        head: centre(LEVELS.head), neck: centre(LEVELS.neck), chest: centre(LEVELS.chest), hips,
        l_shoulder, l_elbow, l_hand, r_shoulder, r_elbow, r_hand,
        l_hip: [hips[0] + hipWidth, hips[1], hips[2]], l_knee, l_foot, r_hip: [hips[0] - hipWidth, hips[1], hips[2]], r_knee, r_foot,
    };
}

export const BONES = [['neck', 'head'], ['chest', 'neck'], ['hips', 'chest'], ['chest', 'l_shoulder'], ['l_shoulder', 'l_elbow'], ['l_elbow', 'l_hand'], ['chest', 'r_shoulder'],
    ['r_shoulder', 'r_elbow'], ['r_elbow', 'r_hand'], ['hips', 'l_hip'], ['l_hip', 'l_knee'], ['l_knee', 'l_foot'], ['hips', 'r_hip'], ['r_hip', 'r_knee'], ['r_knee', 'r_foot']];

const identity = () => [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1];
export function multiply(a, b) {  // Spaltenweise wie in glTF und WebGL: Ergebnis = a * b
    const out = new Array(16);
    for (let c = 0; c < 4; ++c)
        for (let r = 0; r < 4; ++r) out[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3];
    return out;
}
function local(node) {
    if (node.matrix) return node.matrix;
    const [x, y, z, w] = node.rotation ?? [0, 0, 0, 1], [sx, sy, sz] = node.scale ?? [1, 1, 1], [tx, ty, tz] = node.translation ?? [0, 0, 0];
    return [(1 - 2 * (y * y + z * z)) * sx, 2 * (x * y + z * w) * sx, 2 * (x * z - y * w) * sx, 0,
        2 * (x * y - z * w) * sy, (1 - 2 * (x * x + z * z)) * sy, 2 * (y * z + x * w) * sy, 0,
        2 * (x * z + y * w) * sz, 2 * (y * z - x * w) * sz, (1 - 2 * (x * x + y * y)) * sz, 0, tx, ty, tz, 1];
}

const COMPONENTS = { 5120: Int8Array, 5121: Uint8Array, 5122: Int16Array, 5123: Uint16Array, 5125: Uint32Array, 5126: Float32Array };
const WIDTH = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4 };

export function parseGlb(buffer) {
    const view = new DataView(buffer);
    if (view.getUint32(0, true) !== 0x46546c67) throw new Error('Keine GLB-Datei');
    let offset = 12, json = null, bin = null;
    while (offset < view.byteLength) {
        const length = view.getUint32(offset, true), type = view.getUint32(offset + 4, true);
        if (type === 0x4e4f534a) json = JSON.parse(new TextDecoder().decode(new Uint8Array(buffer, offset + 8, length)));
        else if (type === 0x004e4942) bin = buffer.slice(offset + 8, offset + 8 + length);
        offset += 8 + length;
    }
    if (!json || !bin) throw new Error('GLB ohne JSON- oder Binärteil');

    const read = (index) => {
        const accessor = json.accessors[index], bufferView = json.bufferViews[accessor.bufferView];
        const Type = COMPONENTS[accessor.componentType], width = WIDTH[accessor.type];
        const start = (bufferView.byteOffset ?? 0) + (accessor.byteOffset ?? 0), stride = bufferView.byteStride ?? Type.BYTES_PER_ELEMENT * width;
        const out = new Type(accessor.count * width), data = new DataView(bin);
        const get = { 5120: 'getInt8', 5121: 'getUint8', 5122: 'getInt16', 5123: 'getUint16', 5125: 'getUint32', 5126: 'getFloat32' }[accessor.componentType];
        for (let i = 0; i < accessor.count; ++i)
            for (let k = 0; k < width; ++k) out[i * width + k] = data[get](start + i * stride + k * Type.BYTES_PER_ELEMENT, true);
        return out;
    };

    const positions = [], indices = [], colors = [], named = new Map();
    let colored = true;
    const visit = (index, parent) => {
        const node = json.nodes[index], world = multiply(parent, local(node));
        if (node.name) named.set(node.name.toLowerCase(), [world[12], world[13], world[14]]);
        if (node.mesh !== undefined) {
            for (const primitive of json.meshes[node.mesh].primitives) {
                if ((primitive.mode ?? 4) !== 4 || primitive.attributes.POSITION === undefined) continue;
                const p = read(primitive.attributes.POSITION), base = positions.length / 3;
                for (let i = 0; i < p.length; i += 3) {
                    const [x, y, z] = [p[i], p[i + 1], p[i + 2]];
                    positions.push(world[0] * x + world[4] * y + world[8] * z + world[12], world[1] * x + world[5] * y + world[9] * z + world[13], world[2] * x + world[6] * y + world[10] * z + world[14]);
                }
                // Farben an den Punkten (COLOR_0), als Kommazahl oder normierte Ganzzahl, mit oder ohne Alpha.
                const colorIndex = primitive.attributes.COLOR_0;
                if (colorIndex === undefined) colored = false;
                else {
                    const accessor = json.accessors[colorIndex], c = read(colorIndex), width = WIDTH[accessor.type];
                    const range = { 5121: 255, 5123: 65535 }[accessor.componentType] ?? 1;
                    for (let i = 0; i < c.length; i += width) colors.push(c[i] / range, c[i + 1] / range, c[i + 2] / range);
                }
                if (primitive.indices !== undefined) for (const i of read(primitive.indices)) indices.push(base + i);
                else for (let i = 0; i < p.length / 3; ++i) indices.push(base + i);
            }
        }
        for (const child of node.children ?? []) visit(child, world);
    };
    for (const rootNode of json.scenes?.[json.scene ?? 0]?.nodes ?? []) visit(rootNode, identity());
    if (positions.length === 0) throw new Error('Modell enthält keine Dreiecke');

    const min = [Infinity, Infinity, Infinity], max = [-Infinity, -Infinity, -Infinity];
    for (let i = 0; i < positions.length; ++i) {
        min[i % 3] = Math.min(min[i % 3], positions[i]);
        max[i % 3] = Math.max(max[i % 3], positions[i]);
    }
    const joints = {};
    let found = 0;
    for (const [name, aliases] of Object.entries(ALIASES)) {
        const hit = aliases.find((alias) => named.has(alias));
        if (hit) {
            joints[name] = named.get(hit);
            ++found;
        }
    }
    const estimated = found < Object.keys(ALIASES).length;
    const flat = new Float32Array(positions);
    const floor = estimated ? findFloor(flat, min, max) : min[1];
    if (estimated) Object.assign(joints, estimateJoints(flat, floor, max[1]));
    return { floor, positions: flat, indices: new Uint32Array(indices), colors: colored && colors.length === positions.length ? new Float32Array(colors) : null, min, max, joints, estimated };
}

export async function loadGlb(url) {
    const response = await fetch(url);
    if (!response.ok) throw new Error(`Modell nicht gefunden: ${url}`);
    return parseGlb(await response.arrayBuffer());
}
