// Zustand der Oberfläche: Profil und Einstellungen, so wie der Host sie als JSON liefert.
// Pfade sind punktgetrennt ("players.boxes", "hotkeys.1").

export class Store {
    #data = { profile: {}, prefs: {} };
    #clean = '';
    #listeners = new Set();

    get(store, path) {
        let node = this.#data[store];
        for (const key of path.split('.')) {
            if (node == null) return undefined;
            node = node[key];
        }
        return node;
    }

    // origin: 'ui' = vom Benutzer geändert (wird dem Host gemeldet), 'host' = vom Host übernommen.
    set(store, path, value, origin = 'ui') {
        const keys = path.split('.');
        let node = this.#data[store];
        for (const key of keys.slice(0, -1)) node = node[key];
        const last = keys.at(-1);
        if (Object.is(node[last], value)) return false;
        node[last] = value;
        this.#emit({ store, path, value, origin });
        return true;
    }

    replace(store, value, origin = 'host') {
        this.#data[store] = structuredClone(value);
        if (store === 'profile') this.#clean = JSON.stringify(this.#data.profile);
        this.#emit({ store, path: '*', value: undefined, origin });
    }

    // Direkter Blick auf die Daten, nur zum Lesen (Vorschau zeichnet daraus in jedem Frame).
    view(store) {
        return this.#data[store];
    }

    snapshot(store) {
        return structuredClone(this.#data[store]);
    }

    get dirty() {
        return JSON.stringify(this.#data.profile) !== this.#clean;
    }

    markClean() {
        this.#clean = JSON.stringify(this.#data.profile);
        this.#emit({ store: 'profile', path: '*', value: undefined, origin: 'host' });
    }

    subscribe(listener) {
        this.#listeners.add(listener);
        return () => this.#listeners.delete(listener);
    }

    #emit(change) {
        for (const listener of [...this.#listeners]) listener(change);
    }
}
