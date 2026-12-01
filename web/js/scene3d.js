// Kleiner WebGL-Renderer für die Modellvorschau: flach schattiert, Rand in der Akzentfarbe, drehbar.
import { multiply } from './glb.js';

const VERTEX = `attribute vec3 position, color; uniform mat4 mvp, mv; varying vec3 view, tint;
void main() { view = (mv * vec4(position, 1.0)).xyz; tint = color; gl_Position = mvp * vec4(position, 1.0); }`;
const FRAGMENT = `#extension GL_OES_standard_derivatives : enable
precision mediump float; varying vec3 view, tint; uniform vec3 base, rim; uniform float dim;
void main() {
    vec3 n = normalize(cross(dFdx(view), dFdy(view)));
    if (n.z < 0.0) n = -n;  // zur Kamera drehen, unabhängig von der Umlaufrichtung der Dreiecke
    float light = 0.45 + 0.55 * clamp(dot(n, normalize(vec3(0.4, 0.7, 0.6))), 0.0, 1.0);
    float edge = pow(1.0 - clamp(abs(dot(n, normalize(-view))), 0.0, 1.0), 2.4);
    gl_FragColor = vec4((base * tint * light + rim * edge * 0.9) * dim, 1.0);
}`;

function perspective(fovY, aspect, near, far) {
    const f = 1 / Math.tan(fovY / 2);
    return [f / aspect, 0, 0, 0, 0, f, 0, 0, 0, 0, (far + near) / (near - far), -1, 0, 0, (2 * far * near) / (near - far), 0];
}

export function createScene(canvas, model) {
    const gl = canvas.getContext('webgl', { alpha: true, antialias: true, premultipliedAlpha: true, preserveDrawingBuffer: true });
    if (!gl || !gl.getExtension('OES_standard_derivatives')) return null;
    const wide = model.positions.length / 3 > 65535;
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
    gl.bufferData(gl.ARRAY_BUFFER, model.positions, gl.STATIC_DRAW);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, gl.createBuffer());
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, wide ? model.indices : new Uint16Array(model.indices), gl.STATIC_DRAW);
    const attribute = gl.getAttribLocation(program, 'position');
    gl.enableVertexAttribArray(attribute);
    gl.vertexAttribPointer(attribute, 3, gl.FLOAT, false, 0, 0);
    // Farben an den Punkten, falls das Modell welche hat; sonst Weiß, dann bestimmt allein die Grundfarbe.
    const tint = gl.getAttribLocation(program, 'color');
    if (model.colors) {
        gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
        gl.bufferData(gl.ARRAY_BUFFER, model.colors, gl.STATIC_DRAW);
        gl.enableVertexAttribArray(tint);
        gl.vertexAttribPointer(tint, 3, gl.FLOAT, false, 0, 0);
    } else {
        gl.vertexAttrib3f(tint, 1, 1, 1);
    }
    gl.enable(gl.DEPTH_TEST);
    const uniform = (name) => gl.getUniformLocation(program, name);

    const centre = [(model.min[0] + model.max[0]) / 2, (model.min[1] + model.max[1]) / 2, (model.min[2] + model.max[2]) / 2];
    const height = model.max[1] - model.min[1], fov = (26 * Math.PI) / 180;
    let mvp = null, width = 1, height2 = 1;

    return {
        // yaw: Drehung um die Hochachse; fill: Anteil der Höhe, den die Figur füllt.
        render(yaw, { base, rim, dim = 1, fill = 0.78, shiftY = 0 }) {
            const ratio = Math.min(2, devicePixelRatio || 1);
            const rect = canvas.getBoundingClientRect();
            width = rect.width;
            height2 = rect.height;
            if (canvas.width !== Math.round(width * ratio) || canvas.height !== Math.round(height2 * ratio)) {
                canvas.width = Math.round(width * ratio);
                canvas.height = Math.round(height2 * ratio);
            }
            gl.viewport(0, 0, canvas.width, canvas.height);
            gl.clearColor(0, 0, 0, 0);
            gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
            const distance = height / fill / (2 * Math.tan(fov / 2));
            const c = Math.cos(yaw), s = Math.sin(yaw);
            // Modell um seine Mitte drehen, dann von der Kamera wegschieben.
            const rotate = [c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, 0, 0, 0, 1];
            const toOrigin = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -centre[0], -centre[1], -centre[2], 1];
            const away = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, shiftY * height, -distance, 1];
            const mv = multiply(away, multiply(rotate, toOrigin));
            mvp = multiply(perspective(fov, width / height2, distance * 0.1, distance * 4), mv);
            gl.uniformMatrix4fv(uniform('mvp'), false, mvp);
            gl.uniformMatrix4fv(uniform('mv'), false, mv);
            gl.uniform3fv(uniform('base'), base);
            gl.uniform3fv(uniform('rim'), rim);
            gl.uniform1f(uniform('dim'), dim);
            gl.drawElements(gl.TRIANGLES, model.indices.length, wide ? gl.UNSIGNED_INT : gl.UNSIGNED_SHORT, 0);
        },
        // Weltpunkt -> Pixel auf der Zeichenfläche (nach dem letzten render()).
        project([x, y, z]) {
            const w = mvp[3] * x + mvp[7] * y + mvp[11] * z + mvp[15];
            return [((mvp[0] * x + mvp[4] * y + mvp[8] * z + mvp[12]) / w * 0.5 + 0.5) * width, (1 - ((mvp[1] * x + mvp[5] * y + mvp[9] * z + mvp[13]) / w * 0.5 + 0.5)) * height2];
        },
        // Rechteck um die Figur auf dem Bildschirm (ohne Sockel); große Netze werden dafür ausgedünnt.
        bounds() {
            const p = model.positions, step = Math.max(1, Math.floor(p.length / 3 / 3000)) * 3;
            let x0 = Infinity, y0 = Infinity, x1 = -Infinity, y1 = -Infinity;
            for (let i = 0; i < p.length; i += step) {
                if (p[i + 1] < model.floor) continue;
                const [x, y] = this.project([p[i], p[i + 1], p[i + 2]]);
                x0 = Math.min(x0, x);
                y0 = Math.min(y0, y);
                x1 = Math.max(x1, x);
                y1 = Math.max(y1, y);
            }
            return { x: x0, y: y0, w: x1 - x0, h: y1 - y0 };
        },
    };
}
