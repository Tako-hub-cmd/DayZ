#include "ui/Ui.h"

#include <cstring>

namespace ui {

// ---------------------------------------------------------------- Focus

void Focus::beginFrame(bool tab, bool shift, bool mouseDown) {
    if (!seen_) current_ = 0;  // das fokussierte Control wurde im letzten Frame nicht mehr gezeichnet
    if (tab) {
        const Entry* list = order_[cur_];
        const int n = count_[cur_];
        const ImGuiID top = top_[cur_];
        int first = -1, last = -1, at = -1;
        for (int i = 0; i < n; ++i) {
            if (list[i].scope != top) continue;
            if (first < 0) first = i;
            last = i;
            if (list[i].id == current_) at = i;
        }
        if (first >= 0) {
            int target = at;
            if (at < 0) {
                target = shift ? last : first;
            } else {
                do {
                    target = shift ? (target - 1 + n) % n : (target + 1) % n;
                } while (list[target].scope != top);
            }
            current_ = fresh_ = list[target].id;
            keyboard_ = true;
        }
    }
    if (mouseDown) keyboard_ = false;
    cur_ ^= 1;
    count_[cur_] = 0;
    top_[cur_] = 0;
    depth_ = 0;
    seen_ = current_ == 0;
}

bool Focus::add(ImGuiID id, bool disabled) {
    if (disabled) {
        if (current_ == id) current_ = 0;
        return false;
    }
    if (count_[cur_] < kMax) order_[cur_][count_[cur_]++] = {id, depth_ > 0 ? stack_[depth_ - 1] : 0};
    if (current_ == id) seen_ = true;
    return current_ == id;
}

void Focus::set(ImGuiID id, bool keyboard) {
    current_ = fresh_ = id;
    keyboard_ = keyboard;
    seen_ = true;
}

bool Focus::takeFresh(ImGuiID id) {
    if (fresh_ != id) return false;
    fresh_ = 0;
    return true;
}

void Focus::pushScope(ImGuiID scope) {
    if (depth_ < 8) stack_[depth_++] = scope;
    top_[cur_] = scope;
}

void Focus::popScope() {
    if (depth_ > 0) --depth_;
}

// ---------------------------------------------------------------- Layers

void Layers::beginFrame(bool esc) {
    topPrev_ = topCur_;
    topCur_ = 0;
    esc_ = esc;
    consumed_ = false;
}

bool Layers::open(ImGuiID id) {
    topCur_ = id;
    if (esc_ && !consumed_ && id == topPrev_) {
        consumed_ = true;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- Ui

void Ui::beginFrame(float deltaSeconds, double now) {
    dt = deltaSeconds;
    time = now;
    ++frame_;
    alpha = 1.0f;
    dl = nullptr;
    dlDepth_ = 0;
    tipCandidate_ = 0;
    focus.beginFrame(ImGui::IsKeyPressed(ImGuiKey_Tab), ImGui::GetIO().KeyShift, ImGui::IsMouseClicked(0));
    layers.beginFrame(ImGui::IsKeyPressed(ImGuiKey_Escape, false));
    if (edit.id != 0 && !focus.has(edit.id)) edit.id = 0;
    static const ImGuiKey navKeys[] = {ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_Space, ImGuiKey_Enter};
    for (ImGuiKey k : navKeys)
        if (ImGui::IsKeyPressed(k, false)) focus.keyboardUsed();
}

void Ui::endFrame() {
    if (tipCandidate_ == 0 || ImGui::IsMouseDown(0)) {
        tipId_ = 0;
        return;
    }
    if (time - tipSince_ < 0.45 || tipText_ == nullptr) return;
    ImDrawList* saved = dl;
    dl = ImGui::GetForegroundDrawList();
    alpha = anim(tipId_ ^ 0x71B0u, 1.0f, t.animFast);
    const ImVec2 ts = measure(Font::Small, tipText_);
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float w = ts.x + px(16), h = px(24);
    float x = ImFloor((tipAnchor_.Min.x + tipAnchor_.Max.x - w) * 0.5f);
    float y = tipAnchor_.Max.y + px(6);
    if (y + h > display.y - px(4)) y = tipAnchor_.Min.y - h - px(6);
    x = ImClamp(x, px(4), ImMax(px(4), display.x - w - px(4)));
    const ImRect r(x, y, x + w, y + h);
    fill(r, t.cardHigh, px(t.radiusControl));
    frameCtl(r, t.hairlineActive);
    textIn(r, Align::Center, t.text, Font::Small, tipText_);
    alpha = 1.0f;
    dl = saved;
}

ImU32 Ui::col(ImU32 c) const {
    if (alpha >= 1.0f) return c;
    const ImU32 a = static_cast<ImU32>(static_cast<float>(c >> IM_COL32_A_SHIFT) * alpha + 0.5f);
    return (c & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
}

ImU32 Ui::withAlpha(ImU32 c, float a) {
    const ImU32 v = static_cast<ImU32>(static_cast<float>(c >> IM_COL32_A_SHIFT) * ImSaturate(a) + 0.5f);
    return (c & ~IM_COL32_A_MASK) | (v << IM_COL32_A_SHIFT);
}

ImU32 Ui::mix(ImU32 a, ImU32 b, float k) {
    k = ImSaturate(k);
    ImU32 out = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        const float ca = static_cast<float>((a >> shift) & 0xFF), cb = static_cast<float>((b >> shift) & 0xFF);
        out |= static_cast<ImU32>(ca + (cb - ca) * k + 0.5f) << shift;
    }
    return out;
}

ImFont* Ui::font(Font f) const {
    switch (f) {
        case Font::Title:
            return fonts.semibold;
        case Font::Caps:
        case Font::Display:
            return fonts.display ? fonts.display : fonts.semibold;
        case Font::DisplayLarge:
            return fonts.displayBold ? fonts.displayBold : fonts.semibold;
        case Font::Mono:
        case Font::MonoSmall:
            return fonts.mono;
        default:
            return fonts.regular;
    }
}

float Ui::fontSize(Font f) const {
    switch (f) {
        case Font::Small:
        case Font::MonoSmall:
            return px(t.fontSmall);
        case Font::Caps:
            return px(t.fontCaps);
        case Font::Display:
            return px(15);
        case Font::DisplayLarge:
            return px(22);
        default:
            return px(t.fontBody);
    }
}

float Ui::tracking(Font f) const {
    const float size = fontSize(f);
    if (f == Font::Caps) return ImMax(1.0f, ImFloor(t.capsTracking * size + 0.5f));
    if (f == Font::Display || f == Font::DisplayLarge) return ImMax(1.0f, ImFloor(0.04f * size + 0.5f));
    return 0.0f;
}

ImVec2 Ui::measure(Font f, const char* begin, const char* end) const {
    if (!end) end = begin + std::strlen(begin);
    ImFont* fn = font(f);
    const float size = fontSize(f);
    const float track = tracking(f);
    if (track <= 0.0f) return fn->CalcTextSizeA(size, FLT_MAX, 0.0f, begin, end);
    // Gesperrt gesetzt: Zeichen einzeln, Abstand auf ganze Pixel.
    float w = 0;
    int n = 0;
    for (const char* p = begin; p < end; ++n) {
        unsigned int c = 0;
        const int len = ImTextCharFromUtf8(&c, p, end);
        if (len <= 0) break;
        w += ImFloor(fn->CalcTextSizeA(size, FLT_MAX, 0.0f, p, p + len).x + 0.5f);
        p += len;
    }
    return ImVec2(w + track * static_cast<float>(n > 1 ? n - 1 : 0), size);
}

void Ui::text(ImVec2 pos, ImU32 color, Font f, const char* begin, const char* end) {
    if (!end) end = begin + std::strlen(begin);
    ImFont* fn = font(f);
    const float size = fontSize(f);
    pos = ImVec2(ImFloor(pos.x), ImFloor(pos.y));
    const float track = tracking(f);
    if (track <= 0.0f) {
        dl->AddText(fn, size, pos, col(color), begin, end);
        return;
    }
    for (const char* p = begin; p < end;) {
        unsigned int c = 0;
        const int len = ImTextCharFromUtf8(&c, p, end);
        if (len <= 0) break;
        dl->AddText(fn, size, pos, col(color), p, p + len);
        pos.x += ImFloor(fn->CalcTextSizeA(size, FLT_MAX, 0.0f, p, p + len).x + 0.5f) + track;
        p += len;
    }
}

void Ui::textIn(const ImRect& r, Align align, ImU32 color, Font f, const char* begin, const char* end) {
    if (!end) end = begin + std::strlen(begin);
    const float size = fontSize(f);
    const float y = r.Min.y + ImFloor((r.GetHeight() - size) * 0.5f);
    const float avail = r.GetWidth();
    const ImVec2 ts = measure(f, begin, end);
    if (ts.x <= avail || f == Font::Caps) {
        const float x = align == Align::Left ? r.Min.x : (align == Align::Right ? r.Max.x - ts.x : r.Min.x + (avail - ts.x) * 0.5f);
        text(ImVec2(x, y), color, f, begin, end);
        return;
    }
    // Zu lang: abschneiden und mit Auslassungspunkten enden. Die Breite der Zeile ändert sich dadurch nie.
    static const char kEllipsis[] = "\xE2\x80\xA6";
    ImFont* fn = font(f);
    const float ew = fn->CalcTextSizeA(size, FLT_MAX, 0.0f, kEllipsis).x;
    const char* cut = begin;
    fn->CalcTextSizeA(size, ImMax(0.0f, avail - ew), 0.0f, begin, end, &cut);
    const float w = fn->CalcTextSizeA(size, FLT_MAX, 0.0f, begin, cut).x;
    text(ImVec2(r.Min.x, y), color, f, begin, cut);
    text(ImVec2(r.Min.x + w, y), color, f, kEllipsis);
}

void Ui::fill(const ImRect& r, ImU32 color, float rounding) { dl->AddRectFilled(r.Min, r.Max, col(color), rounding); }

void Ui::gradient(const ImRect& r, ImU32 from, ImU32 to, float rounding, bool horizontal) {
    const ImU32 a = col(from), b = col(to);
    const int first = dl->VtxBuffer.Size;
    dl->AddRectFilled(r.Min, r.Max, a, rounding);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, first, dl->VtxBuffer.Size, r.Min, horizontal ? ImVec2(r.Max.x, r.Min.y) : ImVec2(r.Min.x, r.Max.y), a, b);
}

void Ui::glow(const ImRect& r, ImU32 color, float rounding, float strength) {
    const float a = t.glowStrength * strength;
    if (a <= 0.0f) return;
    fx.glow(dl, r.Min, r.Max, col(withAlpha(color, a)), rounding, px(t.glowSpread));
}

void Ui::shadow(const ImRect& r, float rounding, float opacity) {
    const float drop = px(4);
    fx.glow(dl, ImVec2(r.Min.x, r.Min.y + drop), ImVec2(r.Max.x, r.Max.y + drop), col(IM_COL32(0, 0, 0, static_cast<int>(ImSaturate(opacity) * 255.0f + 0.5f))), rounding, px(t.glowSpread) * 1.25f);
}

void Ui::stroke(const ImRect& r, ImU32 color, float rounding, float thickness) {
    const int n = ImMax(1, static_cast<int>(thickness + 0.5f));
    for (int i = 0; i < n; ++i) {
        const float d = static_cast<float>(i);
        dl->AddRect(ImVec2(r.Min.x + d, r.Min.y + d), ImVec2(r.Max.x - d, r.Max.y - d), col(color), ImMax(0.0f, rounding - d));
    }
}

void Ui::hline(float x0, float x1, float y, ImU32 color) { dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + ImMax(1.0f, px(t.hairlineWidth))), col(color)); }
void Ui::vline(float x, float y0, float y1, ImU32 color) { dl->AddRectFilled(ImVec2(x, y0), ImVec2(x + ImMax(1.0f, px(t.hairlineWidth)), y1), col(color)); }

void Ui::frame(const ImRect& r, ImU32 color) {
    if (fx.ready())
        fx.frameOuter(dl, r.Min, r.Max, col(color));
    else
        stroke(r, color, px(t.radiusOuter));
}

void Ui::frameCtl(const ImRect& r, ImU32 color) {
    if (fx.ready())
        fx.frameControl(dl, r.Min, r.Max, col(color));
    else
        stroke(r, color, px(t.radiusControl));
}

void Ui::ring(const ImRect& r, float rounding) {
    const float w = ImMax(1.0f, px(t.focusRingWidth)), off = px(t.focusRingOffset) + w;
    stroke(ImRect(r.Min.x - off, r.Min.y - off, r.Max.x + off, r.Max.y + off), t.focusRing, rounding + off, w);
}

void Ui::icon(Icon ic, const ImRect& box, ImU32 color, float size, float stroke, float fit) {
    const float sz = px(size);
    const ImVec2 o(ImFloor(box.Min.x + (box.GetWidth() - sz) * 0.5f), ImFloor(box.Min.y + (box.GetHeight() - sz) * 0.5f));
    assets::drawIcon(dl, ic, o, sz, col(color), ImMax(1.0f, stroke * s), fit);
}

Ui::AnimSlot& Ui::slot(ImGuiID id) {
    const int mask = kAnimSlots - 1;
    int freeIndex = -1;
    for (int probe = 0; probe < 24; ++probe) {
        const int i = static_cast<int>((id + static_cast<ImGuiID>(probe)) & static_cast<ImGuiID>(mask));
        AnimSlot& a = anims_[i];
        if (a.id == id) return a;
        if (freeIndex < 0 && (a.id == 0 || frame_ - a.frame > 900)) freeIndex = i;
    }
    AnimSlot& a = anims_[freeIndex >= 0 ? freeIndex : static_cast<int>(id & static_cast<ImGuiID>(mask))];
    a = AnimSlot{};
    a.id = id;
    a.frame = -1;
    return a;
}

float Ui::anim(ImGuiID id, float target, float milliseconds) {
    AnimSlot& a = slot(id);
    if (a.frame < 0) {
        a.from = a.to = a.value = target;
        a.t = 1.0f;
    }
    a.frame = frame_;
    if (a.to != target) {
        a.from = a.value;
        a.to = target;
        a.t = 0.0f;
    }
    if (reduceMotion || milliseconds <= 0.0f) {
        a.t = 1.0f;
        a.value = target;
    } else if (a.t < 1.0f) {
        a.t = ImMin(1.0f, a.t + dt * 1000.0f / milliseconds);
        const float inv = 1.0f - a.t;
        a.value = a.from + (a.to - a.from) * (1.0f - inv * inv * inv);
    }
    return a.value;
}

float Ui::spring(ImGuiID id, float target, float frequencyHz, float damping) {
    AnimSlot& a = slot(id ^ 0x5B1C3A7u);
    if (a.frame < 0) {
        a.value = target;
        a.velocity = 0.0f;
    }
    a.frame = frame_;
    // Ein Frame-Sprung (Alt-Tab, Haltepunkt) würde die Integration sprengen: dann direkt ans Ziel.
    if (reduceMotion || frequencyHz <= 0.0f || dt > 0.25f) {
        a.value = target;
        a.velocity = 0.0f;
        return a.value;
    }
    const float omega = 6.28318530718f * frequencyHz;
    float left = dt;
    for (int i = 0; i < 32 && left > 0.0f; ++i) {
        const float h = ImMin(left, 1.0f / 240.0f);
        a.velocity += (-omega * omega * (a.value - target) - 2.0f * damping * omega * a.velocity) * h;
        a.value += a.velocity * h;
        left -= h;
    }
    if (ImFabs(a.value - target) < 0.0005f && ImFabs(a.velocity) < 0.01f) {
        a.value = target;
        a.velocity = 0.0f;
    }
    return a.value;
}

float Ui::ease(Ease e, float x) {
    if (x <= 0.0f) return 0.0f;
    if (x >= 1.0f) return 1.0f;
    switch (e) {
        case Ease::OutBack: {
            const float c1 = 1.70158f, c3 = c1 + 1.0f, u = x - 1.0f;
            return 1.0f + c3 * u * u * u + c1 * u * u;
        }
        case Ease::InOutQuint: {
            if (x < 0.5f) return 16.0f * x * x * x * x * x;
            const float u = -2.0f * x + 2.0f;
            return 1.0f - u * u * u * u * u * 0.5f;
        }
        default: {
            const float inv = 1.0f - x;
            return 1.0f - inv * inv * inv;
        }
    }
}

void Ui::beginEnter(double since) {
    enterSince_ = since;
    enterIndex_ = 0;
    entering_ = true;
}

void Ui::endEnter() {
    entering_ = false;
    alpha = 1.0f;
}

float Ui::enterNext() { return entering_ ? enterProgress(enterIndex_++) : 1.0f; }

float Ui::enterProgress(int index) const {
    if (reduceMotion || enterSince_ < 0.0 || t.animBase <= 0.0f) return 1.0f;
    const float ms = static_cast<float>((time - enterSince_) * 1000.0) - static_cast<float>(index) * t.staggerMs;
    return ease(Ease::OutCubic, ms / t.animBase);
}

Hit Ui::hit(ImGuiID id, const ImRect& r, bool disabled, bool focusable) {
    Hit h;
    if (disabled || r.GetWidth() < 1.0f || r.GetHeight() < 1.0f) {
        if (focusable) focus.add(id, true);
        return h;
    }
    ImGui::PushID(static_cast<int>(id));
    ImGui::SetCursorScreenPos(r.Min);
    h.clicked = ImGui::InvisibleButton("##h", r.GetSize(), ImGuiButtonFlags_MouseButtonLeft);
    h.hovered = ImGui::IsItemHovered();
    h.held = ImGui::IsItemActive();
    h.pressed = ImGui::IsItemActivated();
    h.dbl = h.hovered && ImGui::IsMouseDoubleClicked(0);
    ImGui::PopID();
    if (focusable) {
        if (h.pressed) focus.set(id, false);
        h.focused = focus.add(id, false);
        h.ring = h.focused && focus.keyboard();
    }
    h.activated = h.clicked || (h.focused && !typing() && (key(ImGuiKey_Space, false) || key(ImGuiKey_Enter, false) || key(ImGuiKey_KeypadEnter, false)));
    return h;
}

bool Ui::hovering(const ImRect& r) const {
    return ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && r.Contains(ImGui::GetIO().MousePos);
}

bool Ui::key(ImGuiKey k, bool repeat) const { return ImGui::IsKeyPressed(k, repeat); }

void Ui::beginOverlay(const char* name, const ImRect& r, bool appearing) {
    ImGui::SetNextWindowPos(r.Min);
    ImGui::SetNextWindowSize(r.GetSize());
    if (appearing) ImGui::SetNextWindowFocus();
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoDocking;
    ImGui::Begin(name, nullptr, flags);
    ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    if (dlDepth_ < 4) dlStack_[dlDepth_++] = dl;
    dl = ImGui::GetWindowDrawList();
}

void Ui::endOverlay() {
    ImGui::End();
    if (dlDepth_ > 0) dl = dlStack_[--dlDepth_];
}

void Ui::tooltip(ImGuiID id, const Hit& h, const ImRect& anchor, const char* text) {
    if (!text || !*text || (!h.hovered && !h.ring)) return;
    tipCandidate_ = id;
    if (tipId_ != id) {
        tipId_ = id;
        tipSince_ = h.ring && !h.hovered ? time - 1.0 : time;
    }
    tipAnchor_ = anchor;
    tipText_ = text;
}

}  // namespace ui
