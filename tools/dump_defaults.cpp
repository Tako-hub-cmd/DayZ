// Schreibt die Standardwerte von Profil und Einstellungen als JSON nach stdout. Die Web-Oberfläche nutzt sie
// im Browser-Testmodus (ohne Host) als Ausgangszustand.
//   g++ -std=c++20 -Isrc -I<json>/single_include tools/dump_defaults.cpp src/config/Config.cpp -o dump_defaults
#include <cstdio>

#include "config/Config.h"

int main() {
    std::printf("{\n\"profile\": %s,\n\"prefs\": %s,\n\"profileSchema\": %s\n}\n", cfg::serializeProfile(cfg::Profile{}).c_str(), cfg::serializePrefs(cfg::Prefs{}).c_str(), cfg::profileSchemaJson().c_str());
    return 0;
}
