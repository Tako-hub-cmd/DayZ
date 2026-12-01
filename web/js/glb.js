// Lädt ein glTF-Binärmodell (.glb): alle Dreiecksnetze in Weltkoordinaten und die Gelenke der Figur.
// Gelenke werden über Knotennamen gefunden ("j_head", aber auch übliche Rig-Namen wie "Head", "Spine3").
// Fehlen sie, wird die Standardfigur auf die Größe des Modells gebracht.

const ALIASES = {
    head: ['j_head', 'head'], neck: ['j_neck', 'neck'], chest: ['j_chest', 'spine3', 'spine2', 'upperchest', 'chest'], hips: ['j_hips', 'pelvis', 'hips'],
    l_shoulder: ['j_l_shoulder', 'leftarm', 'l_upperarm', 'leftshoulder'], l_elbow: ['j_l_elbow', 'leftforearm', 'l_forearm'], l_hand: ['j_l_hand', 'lefthand', 'l_hand'],
    r_shoulder: ['j_r_shoulder', 'rightarm', 'r_upperarm', 'rightshoulder'], r_elbow: ['j_r_elbow', 'rightforearm', 'r_forearm'], r_hand: ['j_r_hand', 'righthand', 'r_hand'],
    l_hip: ['j_l_hip', 'leftupleg', 'l_thigh'], l_knee: ['j_l_knee', 'leftleg', 'l_calf'], l_foot: ['j_l_foot', 'leftfoot', 'l_foot'],
    r_hip: ['j_r_hip', 'rightupleg', 'r_thigh'], r_knee: ['j_r_knee', 'rightleg', 'r_calf'], r_foot: ['j_r_foot', 'rightfoot', 'r_foot'],
};
// Standardfigur: stehend, 1,8 m, in Metern (x: links der Figur positiv, y: Höhe, z: vorn positiv). Sie ist die
// Vorschau, solange kein Modell geladen ist, und die Vorlage für Modelle ohne benannte Knochen.
export const DEFAULT_FIGURE = {
    min: [-0.34, 0, -0.16], max: [0.34, 1.8, 0.16],
    joints: {
        head: [0, 1.66, 0], neck: [0, 1.52, 0], chest: [0, 1.36, 0], hips: [0, 0.98, 0],
        l_shoulder: [0.19, 1.46, 0], l_elbow: [0.25, 1.17, -0.02], l_hand: [0.27, 0.9, 0.04],
        r_shoulder: [-0.19, 1.46, 0], r_elbow: [-0.25, 1.17, -0.02], r_hand: [-0.27, 0.9, 0.04],
        l_hip: [0.1, 0.95, 0], l_knee: [0.11, 0.52, 0.02], l_foot: [0.11, 0.08, 0],
        r_hip: [-0.1, 0.95, 0], r_knee: [-0.11, 0.52, 0.02], r_foot: [-0.11, 0.08, 0],
    },
};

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

    const positions = [], indices = [], named = new Map();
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
    // Nennt das Modell nicht alle Gelenke, steht die Standardfigur Pate, auf seine Größe gebracht.
    const complete = found === Object.keys(ALIASES).length;
    if (!complete) {
        const scale = (max[1] - min[1]) / (DEFAULT_FIGURE.max[1] - DEFAULT_FIGURE.min[1]), cx = (min[0] + max[0]) / 2, cz = (min[2] + max[2]) / 2;
        for (const [name, [x, y, z]] of Object.entries(DEFAULT_FIGURE.joints)) joints[name] = [cx + x * scale, min[1] + y * scale, cz + z * scale];
    }
    return { positions: new Float32Array(positions), indices: new Uint32Array(indices), min, max, joints, named: complete };
}

export async function loadGlb(url) {
    const response = await fetch(url);
    if (!response.ok) throw new Error(`Modell nicht gefunden: ${url}`);
    return parseGlb(await response.arrayBuffer());
}
