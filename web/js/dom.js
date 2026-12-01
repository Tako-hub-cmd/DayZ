// Kleine Helfer für DOM-Aufbau.

export function h(tag, attrs = {}, ...children) {
    const el = document.createElement(tag);
    for (const [name, value] of Object.entries(attrs)) {
        if (value === false || value == null) continue;
        if (name === 'class') el.className = value;
        else if (name === 'html') el.innerHTML = value;
        else if (name === 'dataset') Object.assign(el.dataset, value);
        else if (name.startsWith('on')) el.addEventListener(name.slice(2), value);
        else el.setAttribute(name, value === true ? '' : value);
    }
    for (const child of children.flat()) {
        if (child == null || child === false) continue;
        el.append(child.nodeType ? child : document.createTextNode(String(child)));
    }
    return el;
}

export const clamp = (value, min, max) => Math.min(max, Math.max(min, value));
