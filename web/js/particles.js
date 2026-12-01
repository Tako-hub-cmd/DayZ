// Hintergrund-Glut und kurze Funken auf einer Canvas hinter dem Fenster. Fester Pool, kein Speicher pro Frame.
const MAX = 128, MAX_EMBERS = 90;

export function createParticles(canvas) {
    const ctx = canvas.getContext('2d');
    const pool = Array.from({ length: MAX }, () => ({ life: 0, age: 0, x: 0, y: 0, vx: 0, vy: 0, size: 0, peak: 0, phase: 0, ember: false }));
    let enabled = false, running = false, last = 0, debt = 0, color = '255 51 85', width = 0, height = 0;

    const resize = () => {
        const ratio = Math.min(2, devicePixelRatio || 1);
        width = innerWidth;
        height = innerHeight;
        canvas.width = Math.round(width * ratio);
        canvas.height = Math.round(height * ratio);
        ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
    };
    addEventListener('resize', resize);
    resize();

    const spawn = () => pool.find((p) => p.life <= 0) ?? pool.reduce((a, b) => (a.age / a.life > b.age / b.life ? a : b));
    const count = (ember) => pool.reduce((n, p) => n + (p.life > 0 && (ember === undefined || p.ember === ember) ? 1 : 0), 0);

    function frame(now) {
        if (!enabled) {
            running = false;
            ctx.clearRect(0, 0, width, height);
            return;
        }
        const dt = Math.min(0.1, (now - last) / 1000 || 0);
        last = now;
        debt += Math.min(14, (width * height) / 150000) * dt;
        while (debt >= 1) {
            debt -= 1;
            if (count(true) >= MAX_EMBERS) continue;
            Object.assign(spawn(), { ember: true, age: 0, life: 5 + Math.random() * 5, x: Math.random() * width, y: height * (0.35 + Math.random() * 0.7),
                vx: 0, vy: -(10 + Math.random() * 22), size: 0.8 + Math.random() * 1.8, peak: 0.18 + Math.random() * 0.4, phase: Math.random() * 6.283 });
        }
        ctx.clearRect(0, 0, width, height);
        ctx.globalCompositeOperation = 'lighter';
        for (const p of pool) {
            if (p.life <= 0) continue;
            p.age += dt;
            if (p.age >= p.life || p.y < -10) {
                p.life = 0;
                continue;
            }
            let alpha = p.peak;
            if (p.ember) {
                p.x += Math.cos(p.phase + p.age * 1.3) * 8 * dt;
                p.y += p.vy * dt;
                alpha *= Math.min(1, p.age / 0.8) * Math.min(1, (p.life - p.age) / 1.5);
            } else {
                const drag = Math.max(0, 1 - 3 * dt);
                p.vx *= drag;
                p.vy *= drag;
                p.x += p.vx * dt;
                p.y += p.vy * dt;
                alpha *= 1 - p.age / p.life;
            }
            const radius = p.size * (p.ember ? 3.2 : 2.4);
            const glow = ctx.createRadialGradient(p.x, p.y, 0, p.x, p.y, radius);
            glow.addColorStop(0, `rgb(${color} / ${alpha})`);
            glow.addColorStop(1, `rgb(${color} / 0)`);
            ctx.fillStyle = glow;
            ctx.fillRect(p.x - radius, p.y - radius, radius * 2, radius * 2);
        }
        requestAnimationFrame(frame);
    }

    return {
        setEnabled(value) {
            enabled = value;
            if (!value) {
                for (const p of pool) p.life = 0;
                debt = 0;
                ctx.clearRect(0, 0, width, height);
            } else if (!running) {
                running = true;
                last = performance.now();
                requestAnimationFrame(frame);
            }
        },
        setColor(rgb) {
            color = rgb;
        },
        burst(x, y, amount = 10) {
            if (!enabled) return;
            for (let i = 0; i < amount; ++i) {
                const angle = Math.random() * 6.283, speed = 60 + Math.random() * 90;
                Object.assign(spawn(), { ember: false, age: 0, life: 0.35 + Math.random() * 0.3, x, y, vx: Math.cos(angle) * speed, vy: Math.sin(angle) * speed, size: 1.4 + Math.random() * 1.6, peak: 0.95 });
            }
        },
        alive: () => count(),
    };
}
