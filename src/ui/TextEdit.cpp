#include <cstring>

#include "ui/Ui.h"

// Einzeilige Texteingabe: Einfügemarke, Auswahl, Zwischenablage, UTF-8. Bewusst ohne ImGui::InputText.
namespace ui {
namespace {

constexpr int kMaxEdit = 256;
const char kBullet[] = "\xE2\x80\xA2";

int prevChar(const char* s, int i) {
    if (i <= 0) return 0;
    --i;
    while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) --i;
    return i;
}

int nextChar(const char* s, int len, int i) {
    if (i >= len) return len;
    ++i;
    while (i < len && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) ++i;
    return i;
}

int countChars(const char* s, int bytes) {
    int n = 0;
    for (int i = 0; i < bytes; ++i)
        if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) ++n;
    return n;
}

}  // namespace

EditResult Ui::editText(ImGuiID id, const ImRect& r, char* buf, int cap, Font f, ImU32 color, const Hit& h, bool password, bool numeric) {
    EditResult res;
    if (cap > kMaxEdit) cap = kMaxEdit;
    int len = static_cast<int>(std::strlen(buf));
    ImGuiIO& io = ImGui::GetIO();

    if (edit.id != id) {
        edit = EditState{};
        edit.id = id;
        edit.anchor = 0;
        edit.caret = len;  // beim Betreten alles markieren
        edit.blinkStart = time;
    }
    focus.takeFresh(id);
    edit.caret = ImClamp(edit.caret, 0, len);
    edit.anchor = ImClamp(edit.anchor, 0, len);

    auto eraseSelection = [&]() {
        const int a = ImMin(edit.caret, edit.anchor), b = ImMax(edit.caret, edit.anchor);
        if (a == b) return false;
        std::memmove(buf + a, buf + b, static_cast<size_t>(len - b + 1));
        len -= b - a;
        edit.caret = edit.anchor = a;
        return true;
    };
    auto insert = [&](const char* s, int n) {
        eraseSelection();
        while (n > 0 && len + n >= cap) n = prevChar(s, n);
        if (n <= 0) return;
        std::memmove(buf + edit.caret + n, buf + edit.caret, static_cast<size_t>(len - edit.caret + 1));
        std::memcpy(buf + edit.caret, s, static_cast<size_t>(n));
        edit.caret += n;
        edit.anchor = edit.caret;
        len += n;
        res.changed = true;
    };
    auto moveTo = [&](int pos) {
        edit.caret = pos;
        if (!io.KeyShift) edit.anchor = pos;
        edit.blinkStart = time;
    };

    const bool hasSelection = edit.caret != edit.anchor;
    if (key(ImGuiKey_LeftArrow)) moveTo(hasSelection && !io.KeyShift ? ImMin(edit.caret, edit.anchor) : prevChar(buf, edit.caret));
    if (key(ImGuiKey_RightArrow)) moveTo(hasSelection && !io.KeyShift ? ImMax(edit.caret, edit.anchor) : nextChar(buf, len, edit.caret));
    if (key(ImGuiKey_Home)) moveTo(0);
    if (key(ImGuiKey_End)) moveTo(len);
    if (key(ImGuiKey_Backspace)) {
        if (!eraseSelection() && edit.caret > 0) {
            const int p = prevChar(buf, edit.caret);
            std::memmove(buf + p, buf + edit.caret, static_cast<size_t>(len - edit.caret + 1));
            len -= edit.caret - p;
            edit.caret = edit.anchor = p;
        }
        res.changed = true;
    }
    if (key(ImGuiKey_Delete)) {
        if (!eraseSelection() && edit.caret < len) {
            const int n = nextChar(buf, len, edit.caret);
            std::memmove(buf + edit.caret, buf + n, static_cast<size_t>(len - n + 1));
            len -= n - edit.caret;
        }
        res.changed = true;
    }
    if (io.KeyCtrl) {
        if (key(ImGuiKey_A, false)) {
            edit.anchor = 0;
            edit.caret = len;
        }
        const bool copy = key(ImGuiKey_C, false), cut = key(ImGuiKey_X, false);
        if ((copy || cut) && hasSelection && !password) {
            const int a = ImMin(edit.caret, edit.anchor), b = ImMax(edit.caret, edit.anchor);
            char clip[kMaxEdit];
            std::memcpy(clip, buf + a, static_cast<size_t>(b - a));
            clip[b - a] = 0;
            ImGui::SetClipboardText(clip);
            if (cut) {
                eraseSelection();
                res.changed = true;
            }
        }
        if (key(ImGuiKey_V, false)) {
            if (const char* clip = ImGui::GetClipboardText()) {
                char clean[kMaxEdit];
                int n = 0;
                for (const char* p = clip; *p && n < kMaxEdit - 1; ++p) {
                    const unsigned char c = static_cast<unsigned char>(*p);
                    if (c < 32) continue;
                    if (numeric && !((c >= '0' && c <= '9') || c == '-' || c == '.' || c == ',')) continue;
                    clean[n++] = *p;
                }
                insert(clean, n);
            }
        }
    } else {
        for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
            const unsigned int c = io.InputQueueCharacters[i];
            if (c < 32 || c == 127) continue;
            if (numeric && !((c >= '0' && c <= '9') || c == '-' || c == '.' || c == ',')) continue;
            char utf8[5] = {};
            const int n = ImTextCharToUtf8(utf8, c);
            insert(utf8, n);
        }
    }
    if (key(ImGuiKey_Enter, false) || key(ImGuiKey_KeypadEnter, false)) res.enter = true;
    if (res.changed) edit.blinkStart = time;

    // Anzeige: Passwörter als Punkte, die Indizes werden entsprechend umgerechnet.
    char masked[kMaxEdit * 3 + 1];
    const char* shown = buf;
    int shownLen = len, caretShown = edit.caret, anchorShown = edit.anchor;
    if (password) {
        const int chars = countChars(buf, len);
        for (int i = 0; i < chars; ++i) std::memcpy(masked + i * 3, kBullet, 3);
        masked[chars * 3] = 0;
        shown = masked;
        shownLen = chars * 3;
        caretShown = countChars(buf, edit.caret) * 3;
        anchorShown = countChars(buf, edit.anchor) * 3;
    }
    ImFont* fn = font(f);
    const float size = fontSize(f);
    auto xOf = [&](int index) { return index <= 0 ? 0.0f : fn->CalcTextSizeA(size, FLT_MAX, 0.0f, shown, shown + index).x; };
    auto indexAt = [&](float x) {
        int best = 0;
        float bestDist = FLT_MAX;
        for (int i = 0;; i = nextChar(shown, shownLen, i)) {
            const float d = ImFabs(xOf(i) - x);
            if (d < bestDist) {
                bestDist = d;
                best = i;
            }
            if (i >= shownLen) break;
        }
        return best;
    };
    auto toBuffer = [&](int shownIndex) {
        if (!password) return shownIndex;
        int chars = shownIndex / 3, i = 0;
        while (chars-- > 0) i = nextChar(buf, len, i);
        return i;
    };

    if (h.pressed || (h.held && ImGui::IsMouseDragging(0, 1.0f))) {
        const int pos = toBuffer(indexAt(io.MousePos.x - r.Min.x + edit.scroll));
        edit.caret = pos;
        if (h.pressed && !io.KeyShift) edit.anchor = pos;
        edit.blinkStart = time;
    }
    if (h.dbl) {
        edit.anchor = 0;
        edit.caret = len;
    }
    caretShown = password ? countChars(buf, edit.caret) * 3 : edit.caret;
    anchorShown = password ? countChars(buf, edit.anchor) * 3 : edit.anchor;

    const float caretX = xOf(caretShown), width = r.GetWidth();
    if (caretX - edit.scroll > width - 1.0f) edit.scroll = caretX - width + 1.0f;
    if (caretX - edit.scroll < 0.0f) edit.scroll = caretX;
    if (xOf(shownLen) <= width) edit.scroll = 0.0f;

    const float y = r.Min.y + ImFloor((r.GetHeight() - size) * 0.5f);
    dl->PushClipRect(r.Min, r.Max, true);
    if (caretShown != anchorShown) {
        const float a = xOf(ImMin(caretShown, anchorShown)), b = xOf(ImMax(caretShown, anchorShown));
        fill(ImRect(r.Min.x + a - edit.scroll, y - px(2), r.Min.x + b - edit.scroll, y + size + px(2)), t.accentMuted);
    }
    text(ImVec2(r.Min.x - edit.scroll, y), color, f, shown, shown + shownLen);
    const bool blinkOn = reduceMotion || ImFmod(static_cast<float>(time - edit.blinkStart), 1.06f) < 0.53f;
    if (blinkOn) {
        const float cx = ImFloor(r.Min.x + caretX - edit.scroll);
        fill(ImRect(cx, y - px(1), cx + ImMax(1.0f, px(1)), y + size + px(1)), t.text);
    }
    dl->PopClipRect();

    // Position für das IME-Kompositionsfenster (CJK-Eingabe).
    ImGuiContext& g = *ImGui::GetCurrentContext();
    g.PlatformImeData.WantVisible = true;
    g.PlatformImeData.WantTextInput = true;
    g.PlatformImeData.InputPos = ImVec2(r.Min.x + caretX - edit.scroll, y);
    g.PlatformImeData.InputLineHeight = size;
    g.PlatformImeData.ViewportId = ImGui::GetMainViewport()->ID;
    return res;
}

}  // namespace ui
