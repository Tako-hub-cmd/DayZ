// Ansicht für die Vorschau: rechnet Punkte der Figur auf die Zeichenfläche um und zeichnet – falls ein Modell
// geladen ist – dessen Netz mit WebGL (flach schattiert, Rand in der Akzentfarbe). Ohne Modell bleibt die
// WebGL-Fläche leer; gezeichnet wird dann nur die Knochenfigur auf der 2D-Fläche darüber.
import { multiply } from './glb.js';

const VERTEX = `attribute vec3 position; uniform mat4 mvp, mv; varying vec3 view;
void main() { view = (mv * vec4(position, 1.0)).xyz; gl_Position = mvp * vec4(position, 1.0); }`;
const FRAGMENT = `#extension GL_OES_standard_derivatives : enable
precision mediump float; varying vec3 view; uniform vec3 base, rim; uniform float dim;
void main() {
    vec3 n = normalize(cross(dFdx(view), dFdy(view)));
    if (n.z < 0.0) n = -n;  // zur Kamera drehen, unabhängig von der Umlaufrichtung der Dreiecke
    float light = 0.45 + 0.55 * clamp(dot(n, normalize(vec3(0.4, 0.7, 0.6))), 0.0, 1.0);
    float edge = pow(1.0 - clamp(abs(dot(n, normalize(-view))), 0.0, 1.0), 2.4);
    gl_FragColor = vec4((base * light + rim * edge * 0.9) * dim, 1.0);
}`;

function perspective(fovY, aspect, near, far) {
    const f = 1 / Math.tan(fovY / 2);
    return [f / aspect, 0, 0, 0, 0, f, 0, 0, 0, 0, (far + near) / (near - far), -1, 0, 0, (2 * far * near) / (near - far), 0];
}

function createMesh(canvas, figure) {
    const gl = canvas.getContext('webgl', { alpha: true, antialias: true, premultipliedAlpha: true, preserveDrawingBuffer: true });
    if (!gl || !gl.getExtension('OES_standard_derivatives')) return null;
    const wide = figure.positions.length / 3 > 65535;
    if (wide && !gl.getExtension('OES_element_index_uint')) return null;
    const compile = (type, source) => {
        const shader = gl.createShader(type);
        gl.shaderSource(shader, source);
        gl.compileShader(shader);
        if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(shader));
        return shader;
    };
    const program = gl.createProgram();
    gl.attachShader(program, compile(gl.VERTEX_SHADER, VERTEX));
    gl.attachShader(program, compile(gl.FRAGMENT_SHADER, FRAGMENT));
    gl.linkProgram(program);
    gl.useProgram(program);
    gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
    gl.bufferData(gl.ARRAY_BUFFER, figure.positions, gl.STATIC_DRAW);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, gl.createBuffer());
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, wide ? figure.indices : new Uint16Array(figure.indices), gl.STATIC_DRAW);
    const attribute = gl.getAttribLocation(program, 'position');
    gl.enableVertexAttribArray(attribute);
    gl.vertexAttribPointer(attribute, 3, gl.FLOAT, false, 0, 0);
    gl.enable(gl.DEPTH_TEST);
    const uniform = (name) => gl.getUniformLocation(program, name);
    return {
        draw(mvp, mv, { base, rim, dim }) {
            gl.viewport(0, 0, canvas.width, canvas.height);
            gl.clearColor(0, 0, 0, 0);
            gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
            gl.uniformMatrix4fv(uniform('mvp'), false, mvp);
            gl.uniformMatrix4fv(uniform('mv'), false, mv);
            gl.uniform3fv(uniform('base'), base);
            gl.uniform3fv(uniform('rim'), rim);
            gl.uniform1f(uniform('dim'), dim);
            gl.drawElements(gl.TRIANGLES, figure.indices.length, wide ? gl.UNSIGNED_INT : gl.UNSIGNED_SHORT, 0);
        },
    };
}

// figure: { min, max, joints } und – nur bei einem geladenen Modell – positions und indices.
export function createScene(canvas, figure) {
    const mesh = figure.positions ? createMesh(canvas, figure) : null;
    if (figure.positions && !mesh) return null;

    const centre = [(figure.min[0] + figure.max[0]) / 2, (figure.min[1] + figure.max[1]) / 2, (figure.min[2] + figure.max[2]) / 2];
    const tall = figure.max[1] - figure.min[1], fov = (26 * Math.PI) / 180;
    let mvp = null, width = 1, height = 1;

    const project = ([x, y, z]) => {
        const w = mvp[3] * x + mvp[7] * y + mvp[11] * z + mvp[15];
        return [((mvp[0] * x + mvp[4] * y + mvp[8] * z + mvp[12]) / w * 0.5 + 0.5) * width, (1 - ((mvp[1] * x + mvp[5] * y + mvp[9] * z + mvp[13]) / w * 0.5 + 0.5)) * height];
    };

    return {
        hasMesh: Boolean(mesh),
        // yaw: Drehung um die Hochachse; fill: Anteil der Höhe, den die Figur füllt.
        render(yaw, { base, rim, dim = 1, fill = 0.78, shiftY = 0 }) {
            const ratio = Math.min(2, devicePixelRatio || 1);
            const rect = canvas.getBoundingClientRect();
            width = rect.width;
            height = rect.height;
            const distance = tall / fill / (2 * Math.tan(fov / 2));
            const c = Math.cos(yaw), s = Math.sin(yaw);
            // Figur um ihre Mitte drehen, dann von der Kamera wegschieben.
            const rotate = [c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, 0, 0, 0, 1];
            const toOrigin = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -centre[0], -centre[1], -centre[2], 1];
            const away = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, shiftY * tall, -distance, 1];
            const mv = multiply(away, multiply(rotate, toOrigin));
            mvp = multiply(perspective(fov, width / height, distance * 0.1, distance * 4), mv);
            if (!mesh) return;
            if (canvas.width !== Math.round(width * ratio) || canvas.height !== Math.round(height * ratio)) {
                canvas.width = Math.round(width * ratio);
                canvas.height = Math.round(height * ratio);
            }
            mesh.draw(mvp, mv, { base, rim, dim });
        },
        // Weltpunkt -> Pixel auf der Zeichenfläche (nach dem letzten render()).
        project,
        // Rechteck um die Figur auf dem Bildschirm: um das Netz (große Netze ausgedünnt) oder um die Gelenke.
        bounds() {
            let x0 = Infinity, y0 = Infinity, x1 = -Infinity, y1 = -Infinity;
            const grow = (point) => {
                const [x, y] = project(point);
                x0 = Math.min(x0, x);
                y0 = Math.min(y0, y);
                x1 = Math.max(x1, x);
                y1 = Math.max(y1, y);
            };
            if (mesh) {
                const p = figure.positions, step = Math.max(1, Math.floor(p.length / 3 / 3000)) * 3;
                for (let i = 0; i < p.length; i += step) grow([p[i], p[i + 1], p[i + 2]]);
            } else {
                // Gelenke liegen im Körper: Scheitel, Sohlen und Schulterbreite dazurechnen.
                const j = figure.joints, pad = tall * 0.055;
                for (const point of Object.values(j)) grow(point);
                grow([j.head[0], j.head[1] + pad * 1.6, j.head[2]]);
                grow([j.l_foot[0], j.l_foot[1] - pad * 0.8, j.l_foot[2]]);
                const [a] = project(j.head), [b] = project([j.head[0] + pad, j.head[1], j.head[2]]);
                const margin = Math.abs(b - a) * 1.1;
                x0 -= margin;
                x1 += margin;
            }
            return { x: x0, y: y0, w: x1 - x0, h: y1 - y0 };
        },
    };
}
