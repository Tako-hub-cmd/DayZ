#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/Math.h"

namespace assets {

struct ModelVertex {
    core::Vec3 position;
    core::Vec3 normal;  // Flächennormale: jedes Dreieck hat eigene Ecken (Flat-Shading)
};

struct Joint {
    std::string name;
    core::Vec3 position;  // Weltposition in Metern
    int parent = -1;
};

// API-neutrales Modell. Linkshändig, Y nach oben, Blick nach -Z, Füße auf y = 0.
struct ModelData {
    std::vector<ModelVertex> vertices;
    std::vector<Joint> joints;
    core::Vec3 boundsMin, boundsMax;
    core::Vec3 head;  // Kopfmitte
    bool valid() const { return !vertices.empty(); }
};

// Lädt eine GLB/glTF-Datei. Gelenke sind Knoten mit dem Präfix "j_".
bool loadModel(const std::string& path, ModelData& out, std::string& error);

}  // namespace assets
