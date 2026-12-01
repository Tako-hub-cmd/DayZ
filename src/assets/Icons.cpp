#include "assets/Icons.h"

namespace assets {
namespace {

// Befehle: M x y | L x y | C x1 y1 x2 y2 x y | O cx cy r (Kreis) | Z (schließen) | E (Ende)
constexpr float M = -1, L = -2, C = -3, O = -4, Z = -5, E = -6;

const float kPerson[] = {O, 12, 9.2f, 2.8f, M, 7.5f, 18.5f, C, 7.5f, 15.3f, 9.5f, 14, 12, 14, C, 14.5f, 14, 16.5f, 15.3f, 16.5f, 18.5f,
                         M, 3, 6.5f, L, 3, 3, L, 6.5f, 3, M, 17.5f, 3, L, 21, 3, L, 21, 6.5f,
                         M, 21, 17.5f, L, 21, 21, L, 17.5f, 21, M, 6.5f, 21, L, 3, 21, L, 3, 17.5f, E};
const float kEye[] = {M, 2.5f, 12, C, 5, 7.5f, 8, 6, 12, 6, C, 16, 6, 19, 7.5f, 21.5f, 12,
                      C, 19, 16.5f, 16, 18, 12, 18, C, 8, 18, 5, 16.5f, 2.5f, 12, Z, O, 12, 12, 3, E};
const float kFlask[] = {M, 9, 3.5f, L, 15, 3.5f, M, 10, 3.5f, L, 10, 9, L, 5.3f, 17.4f,
                        C, 4.6f, 18.8f, 5.6f, 20.5f, 7, 20.5f, L, 17, 20.5f,
                        C, 18.4f, 20.5f, 19.4f, 18.8f, 18.7f, 17.4f, L, 14, 9, L, 14, 3.5f,
                        M, 7.8f, 15, L, 16.2f, 15, E};
const float kWarning[] = {M, 12, 4, L, 21, 19.5f, L, 3, 19.5f, Z, M, 12, 10, L, 12, 14.5f, M, 12, 16.8f, L, 12, 17.6f, E};
const float kList[] = {M, 9, 6.5f, L, 20, 6.5f, M, 9, 12, L, 20, 12, M, 9, 17.5f, L, 20, 17.5f,
                       M, 4, 6.5f, L, 5.5f, 6.5f, M, 4, 12, L, 5.5f, 12, M, 4, 17.5f, L, 5.5f, 17.5f, E};
const float kLayers[] = {M, 12, 3.5f, L, 20.5f, 8, L, 12, 12.5f, L, 3.5f, 8, Z,
                         M, 3.5f, 12.3f, L, 12, 16.8f, L, 20.5f, 12.3f, M, 3.5f, 16.5f, L, 12, 21, L, 20.5f, 16.5f, E};
const float kSearch[] = {O, 11, 11, 6.5f, M, 16, 16, L, 20.5f, 20.5f, E};
const float kChevronDown[] = {M, 6, 9, L, 12, 15, L, 18, 9, E};
const float kChevronUp[] = {M, 6, 15, L, 12, 9, L, 18, 15, E};
const float kCheck[] = {M, 5, 12.5f, L, 9.5f, 17, L, 19, 7, E};
const float kClose[] = {M, 6, 6, L, 18, 18, M, 18, 6, L, 6, 18, E};
const float kPlus[] = {M, 12, 5, L, 12, 19, M, 5, 12, L, 19, 12, E};
const float kMinus[] = {M, 5, 12, L, 19, 12, E};
const float kSave[] = {M, 4.5f, 4.5f, L, 16.5f, 4.5f, L, 19.5f, 7.5f, L, 19.5f, 19.5f, L, 4.5f, 19.5f, Z,
                       M, 8, 4.5f, L, 8, 9, L, 15, 9, L, 15, 4.5f, M, 8, 19.5f, L, 8, 14, L, 16, 14, L, 16, 19.5f, E};
const float kFolder[] = {M, 3.5f, 6, L, 10, 6, L, 12, 8.5f, L, 20.5f, 8.5f, L, 20.5f, 18.5f, L, 3.5f, 18.5f, Z, E};
const float kPencil[] = {M, 4.5f, 19.5f, L, 5.5f, 15, L, 15.5f, 5, L, 19, 8.5f, L, 9, 18.5f, Z, M, 13.5f, 7, L, 17, 10.5f, E};
const float kCopy[] = {M, 9, 9, L, 19.5f, 9, L, 19.5f, 19.5f, L, 9, 19.5f, Z,
                       M, 15, 9, L, 15, 4.5f, L, 4.5f, 4.5f, L, 4.5f, 15, L, 9, 15, E};
const float kTrash[] = {M, 4.5f, 7, L, 19.5f, 7, M, 9.5f, 7, L, 9.5f, 4.5f, L, 14.5f, 4.5f, L, 14.5f, 7,
                        M, 6.5f, 7, L, 7.5f, 19.5f, L, 16.5f, 19.5f, L, 17.5f, 7,
                        M, 10, 10.5f, L, 10, 16, M, 14, 10.5f, L, 14, 16, E};
const float kImport[] = {M, 12, 4, L, 12, 14, M, 8, 10.5f, L, 12, 14.5f, L, 16, 10.5f,
                         M, 4.5f, 16, L, 4.5f, 19.5f, L, 19.5f, 19.5f, L, 19.5f, 16, E};
const float kExport[] = {M, 12, 15, L, 12, 4.5f, M, 8, 8.5f, L, 12, 4.5f, L, 16, 8.5f,
                         M, 4.5f, 16, L, 4.5f, 19.5f, L, 19.5f, 19.5f, L, 19.5f, 16, E};
const float kLogo[] = {O, 12, 12, 6, M, 12, 2, L, 12, 7, M, 12, 17, L, 12, 22, M, 2, 12, L, 7, 12, M, 17, 12, L, 22, 12, E};
const float kPlatform[] = {M, 7, 6.5f, L, 17, 6.5f, C, 19, 6.5f, 20.5f, 8, 20.5f, 10, L, 20.5f, 14,
                           C, 20.5f, 16, 19, 17.5f, 17, 17.5f, L, 7, 17.5f, C, 5, 17.5f, 3.5f, 16, 3.5f, 14,
                           L, 3.5f, 10, C, 3.5f, 8, 5, 6.5f, 7, 6.5f, Z,
                           M, 8, 10.5f, L, 8, 13.5f, M, 6.5f, 12, L, 9.5f, 12, M, 14.8f, 11, L, 16, 11, M, 16.8f, 13, L, 18, 13, E};
const float kLogout[] = {M, 10, 4.5f, L, 4.5f, 4.5f, L, 4.5f, 19.5f, L, 10, 19.5f, M, 9, 12, L, 20, 12, M, 16, 8, L, 20, 12, L, 16, 16, E};
const float kInfo[] = {O, 12, 12, 8.5f, M, 12, 11, L, 12, 16.5f, M, 12, 7.4f, L, 12, 8.4f, E};
const float kInbox[] = {M, 4, 13, L, 7, 5.5f, L, 17, 5.5f, L, 20, 13, L, 20, 18.5f, L, 4, 18.5f, Z,
                        M, 4, 13, L, 9, 13, L, 10, 15.5f, L, 14, 15.5f, L, 15, 13, L, 20, 13, E};
const float kRefresh[] = {M, 19.5f, 12, C, 19.5f, 16.1f, 16.1f, 19.5f, 12, 19.5f, C, 7.9f, 19.5f, 4.5f, 16.1f, 4.5f, 12,
                          C, 4.5f, 7.9f, 7.9f, 4.5f, 12, 4.5f, C, 14.6f, 4.5f, 16.9f, 5.8f, 18.2f, 7.8f,
                          M, 18.5f, 4, L, 18.5f, 8, L, 14.5f, 8, E};

const float kCube[] = {M, 3, 5.5f, L, 21, 5.5f, L, 21, 9.5f, L, 3, 9.5f, Z, M, 4.5f, 9.5f, L, 4.5f, 19.5f, L, 19.5f, 19.5f, L, 19.5f, 9.5f,
                       M, 10, 13.5f, L, 14, 13.5f, E};
const float kGlobe[] = {O, 12, 12, 8.5f, M, 3.5f, 12, L, 20.5f, 12, M, 12, 3.5f, C, 8, 7, 8, 17, 12, 20.5f, M, 12, 3.5f, C, 16, 7, 16, 17, 12, 20.5f, E};
const float kRadar[] = {O, 12, 12, 8.5f, O, 12, 12, 4.5f, M, 12, 12, L, 18, 6, O, 12, 12, 0.6f, O, 16.6f, 15.2f, 0.8f, E};
const float kSliders[] = {M, 4, 7, L, 11, 7, M, 15, 7, L, 20, 7, M, 4, 12, L, 7, 12, M, 11, 12, L, 20, 12, M, 4, 17, L, 13, 17, M, 17, 17, L, 20, 17,
                          O, 13, 7, 2, O, 9, 12, 2, O, 15, 17, 2, E};
const float kBiohazard[] = {O, 12, 12, 4.6f, O, 10.6f, 11, 0.7f, O, 13.5f, 13.2f, 0.7f,
                            M, 12, 16.6f, L, 12, 19.4f, M, 8.02f, 14.3f, L, 5.59f, 15.7f, M, 8.02f, 9.7f, L, 5.59f, 8.3f,
                            M, 12, 7.4f, L, 12, 4.6f, M, 15.98f, 9.7f, L, 18.41f, 8.3f, M, 15.98f, 14.3f, L, 18.41f, 15.7f,
                            O, 12, 20.5f, 1, O, 4.64f, 16.25f, 1, O, 4.64f, 7.75f, 1, O, 12, 3.5f, 1, O, 19.36f, 7.75f, 1, O, 19.36f, 16.25f, 1, E};
const float kCrosshair[] = {O, 12, 12, 7.5f, O, 12, 12, 0.7f,
                             M, 12, 2.5f, L, 12, 8, M, 12, 16, L, 12, 21.5f,
                             M, 2.5f, 12, L, 8, 12, M, 16, 12, L, 21.5f, 12, E};

const float kTiles[] = {M, 4, 4, L, 10, 4, L, 10, 10, L, 4, 10, Z, M, 14, 4, L, 20, 4, L, 20, 10, L, 14, 10, Z,
                        M, 4, 14, L, 10, 14, L, 10, 20, L, 4, 20, Z, M, 14, 14, L, 20, 14, L, 20, 20, L, 14, 20, Z,
                        M, 16.2f, 16.2f, L, 17.8f, 16.2f, L, 17.8f, 17.8f, L, 16.2f, 17.8f, Z, E};

const float* const kIcons[] = {
    kPerson, kEye, kFlask, kWarning, kList, kLayers, kSearch, kChevronDown, kChevronUp, kCheck, kClose, kPlus, kMinus,
    kSave, kFolder, kPencil, kCopy, kTrash, kImport, kExport, kLogo, kPlatform, kLogout, kInfo, kInbox, kRefresh,
    kCube, kGlobe, kRadar, kSliders, kBiohazard, kCrosshair, kTiles,
};
static_assert(sizeof(kIcons) / sizeof(kIcons[0]) == static_cast<size_t>(Icon::Count_), "Icon-Tabelle unvollständig");


// Mitte der gezeichneten Form im 24er-Raster. Damit sitzt jedes Icon optisch mittig, auch wenn sein Pfad
// das Raster nicht symmetrisch ausfüllt.
ImVec2 glyphCentre(const float* d, float* extent = nullptr) {
    float x0 = 24, y0 = 24, x1 = 0, y1 = 0;
    auto grow = [&](float x, float y) {
        x0 = x < x0 ? x : x0;
        y0 = y < y0 ? y : y0;
        x1 = x > x1 ? x : x1;
        y1 = y > y1 ? y : y1;
    };
    for (;;) {
        const float op = *d++;
        if (op == M || op == L) {
            grow(d[0], d[1]);
            d += 2;
        } else if (op == C) {
            grow(d[4], d[5]);
            d += 6;
        } else if (op == O) {
            grow(d[0] - d[2], d[1] - d[2]);
            grow(d[0] + d[2], d[1] + d[2]);
            d += 3;
        } else if (op == E) {
            break;
        }
    }
    if (extent) *extent = (x1 - x0) > (y1 - y0) ? (x1 - x0) : (y1 - y0);
    return ImVec2((x0 + x1) * 0.5f, (y0 + y1) * 0.5f);
}

}  // namespace

void drawIcon(ImDrawList* dl, Icon icon, ImVec2 o, float size, ImU32 color, float stroke, float fit) {
    const float* d = kIcons[static_cast<int>(icon)];
    float extent = 24.0f;
    const ImVec2 centre = glyphCentre(d, &extent);
    // fit > 0: die gezeichnete Form füllt diesen Anteil der Kantenlänge, damit Icons einer Reihe gleich groß wirken.
    const float k = fit > 0.0f && extent > 0.0f ? size * fit / extent : size / 24.0f;
    o.x += size * 0.5f - centre.x * k;
    o.y += size * 0.5f - centre.y * k;
    auto pt = [&](float x, float y) { return ImVec2(o.x + x * k, o.y + y * k); };
    // Runde Strichenden und Ecken: nach dem Strich ein Punkt auf jedem Eckpunkt des Teilpfads.
    ImVec2 joints[24];
    int jointCount = 0;
    auto joint = [&](ImVec2 p) {
        if (jointCount < 24) joints[jointCount++] = p;
        return p;
    };
    auto strokePath = [&](ImDrawFlags flags) {
        dl->PathStroke(color, flags, stroke);
        if (stroke >= 1.5f)
            for (int i = 0; i < jointCount; ++i) dl->AddCircleFilled(joints[i], stroke * 0.5f, color, 8);
        jointCount = 0;
    };
    bool open = false;
    for (;;) {
        const float op = *d++;
        if (op == M) {
            if (open) strokePath(ImDrawFlags_None);
            dl->PathLineTo(joint(pt(d[0], d[1])));
            d += 2;
            open = true;
        } else if (op == L) {
            dl->PathLineTo(joint(pt(d[0], d[1])));
            d += 2;
        } else if (op == C) {
            dl->PathBezierCubicCurveTo(pt(d[0], d[1]), pt(d[2], d[3]), joint(pt(d[4], d[5])));
            d += 6;
        } else if (op == O) {
            if (open) strokePath(ImDrawFlags_None);
            open = false;
            dl->AddCircle(pt(d[0], d[1]), d[2] * k, color, 0, stroke);
            d += 3;
        } else if (op == Z) {
            strokePath(ImDrawFlags_Closed);
            open = false;
        } else {
            if (open) strokePath(ImDrawFlags_None);
            break;
        }
    }
}

void drawLogo(ImDrawList* dl, ImVec2 o, float size, ImU32 ink, ImU32 line) {
    const float k = size / 64.0f;
    auto pt = [&](float x, float y) { return ImVec2(o.x + x * k, o.y + y * k); };
    // Rahmen mit zwei abgeschrägten Ecken (oben links, unten rechts), Mittellinie eines 4 Einheiten breiten Strichs.
    const ImVec2 frame[] = {pt(12.83f, 5), pt(59, 5), pt(59, 50.2f), pt(50.2f, 59), pt(5, 59), pt(5, 12.83f)};
    dl->AddPolyline(frame, 6, ink, ImDrawFlags_Closed, 4.0f * k);
    // "N": linker Balken mit schräger Spitze, nach unten spitz zulaufende Diagonale, rechter Balken.
    const ImVec2 bar[] = {pt(17, 8.3f), pt(23, 15.8f), pt(23, 47), pt(17, 47)};
    const ImVec2 diagonal[] = {pt(23, 15.8f), pt(47, 47.8f), pt(47, 55), pt(23, 25.5f)};
    const ImVec2 right[] = {pt(41, 17), pt(47, 17), pt(47, 47.8f), pt(41, 39.8f)};
    dl->AddConvexPolyFilled(bar, 4, ink);
    dl->AddConvexPolyFilled(diagonal, 4, ink);
    dl->AddConvexPolyFilled(right, 4, ink);
    const ImVec2 zigzag[] = {pt(7, 40.2f), pt(25.8f, 28.8f), pt(36.3f, 33.8f), pt(47, 26), pt(58, 33.3f)};
    dl->AddPolyline(zigzag, 5, line, ImDrawFlags_None, 3.8f * k);
}

}  // namespace assets
