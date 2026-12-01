#pragma once
#include <imgui.h>

// Icons als Vektorpfade im 24er-Raster. Gezeichnet wird ausschließlich über ImDrawList,
// daher bei jeder DPI-Stufe scharf. Definitionen: Icons.cpp.
namespace assets {

enum class Icon : int {
    Person, Eye, Flask, Warning, List, Layers,
    Search, ChevronDown, ChevronUp, Check, Close, Plus, Minus,
    Save, Folder, Pencil, Copy, Trash, Import, Export,
    Logo, Platform, Logout, Info, Inbox, Refresh,
    Cube, Globe, Radar, Sliders, Biohazard, Crosshair,
    Count_
};

// Zeichnet das Icon in ein size*size großes Quadrat ab topLeft. stroke in Pixeln.
void drawIcon(ImDrawList* dl, Icon icon, ImVec2 topLeft, float size, ImU32 color, float stroke, float fit = 0.0f);

}  // namespace assets
