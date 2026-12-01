// Verbindung zum Host (WebView2). Ohne Host – im Browser – antwortet ein Platzhalter mit Beispieldaten.
//
// Oberfläche -> Host:  ready | set {store, path, value} | slot {action, name, to?} | window {x, y}
//                      | visible {value} | openProfile | import | export {name}
// Host -> Oberfläche:  init {profile, prefs, slots, user, stats, system} | profile {profile, slot?}
//                      | slots {slots} | visible {value} | stats {frameMs} | notice {text, detail?, tone?}

export function createBridge(receive) {
    const sent = [];
    const webview = window.chrome?.webview;
    let mock = null;
    if (webview) webview.addEventListener('message', (event) => receive(event.data));
    return {
        hosted: Boolean(webview),
        sent,
        attachMock(handler) {
            mock = handler;
        },
        send(message) {
            sent.push(message);
            if (sent.length > 400) sent.shift();
            if (webview) webview.postMessage(message);
            else mock?.(message);
        },
    };
}
