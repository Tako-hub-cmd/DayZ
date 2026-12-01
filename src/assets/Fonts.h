#pragma once
#include <imgui.h>
#include <string>

namespace assets {

struct FontSet {
    ImFont* regular = nullptr;
    ImFont* semibold = nullptr;
    ImFont* mono = nullptr;
};

// Lädt Inter (UI) und JetBrains Mono (Zahlen) aus assetDir/fonts und hängt die CJK-Systemschriften als
// Fallback an. FreeType mit leichtem Hinting; die Glyphendeckung wird mit textGamma korrigiert.
// Mit dem dynamischen Font-System (ImGui 1.92+) entstehen Glyphen je Größe bei Bedarf, ein Bereich
// muss nicht vorab festgelegt werden. Fehlende Dateien fallen auf Segoe UI / Consolas zurück.
FontSet loadFonts(ImFontAtlas* atlas, const std::string& assetDir, float textGamma, std::string& log);

}  // namespace assets
