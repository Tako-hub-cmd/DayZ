// Verbindung zum Host (WebView2). Ohne Host – im Browser – antwortet ein Platzhalter mit Beispieldaten.
//
// Oberfläche -> Host:  ready | set {store, path, value} | slot {action, name, to?} | window {x, y}
//                      | visible {value} | openProfile | import | export {name} | quit | login | logout
//                      | region {rects: [[x, y, w, h], …]}   (Gerätepixel; nur dort fängt das Fenster Klicks ab)
// Host -> Oberfläche:  init {profile, prefs, slots, activeSlot, user, stats, system} | profile {profile, slot?}
//                      | prefs {prefs} | slots {slots, activeSlot} | saved | visible {value} | stats {frameMs}
//                      | notice {text, detail?, tone?}   (text ist eine ID aus Strings.def)
//                      | auth {phase: signedOut|starting|waiting|signedIn|failed, error, profile?}  (nur der Host)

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
