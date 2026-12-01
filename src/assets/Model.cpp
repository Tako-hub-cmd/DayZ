#include "assets/Model.h"

#include <cstring>

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

namespace assets {
namespace {

// glTF ist rechtshändig (+Z vorn). Für Direct3D wird Z gespiegelt und die Umlaufrichtung getauscht.
core::Vec3 toLeftHanded(const float m[16], const float p[3]) {
    const float x = m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12];
    const float y = m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13];
    const float z = m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14];
    return {x, y, -z};
}

bool isJoint(const cgltf_node* n) { return n != nullptr && n->name != nullptr && std::strncmp(n->name, "j_", 2) == 0; }

}  // namespace

bool loadModel(const std::string& path, ModelData& out, std::string& error) {
    cgltf_options options{};
    cgltf_data* data = nullptr;
    if (cgltf_parse_file(&options, path.c_str(), &data) != cgltf_result_success) {
        error = "Modell nicht lesbar: " + path;
        return false;
    }
    if (cgltf_load_buffers(&options, data, path.c_str()) != cgltf_result_success || cgltf_validate(data) != cgltf_result_success) {
        cgltf_free(data);
        error = "Modell ist beschädigt: " + path;
        return false;
    }

    ModelData model;
    std::vector<int> jointIndexOfNode(data->nodes_count, -1);
    for (cgltf_size i = 0; i < data->nodes_count; ++i) {
        const cgltf_node* node = &data->nodes[i];
        float world[16];
        cgltf_node_transform_world(node, world);

        if (isJoint(node)) {
            const float origin[3] = {0, 0, 0};
            jointIndexOfNode[i] = static_cast<int>(model.joints.size());
            model.joints.push_back({node->name + 2, toLeftHanded(world, origin), -1});
        }
        if (node->mesh == nullptr) continue;

        for (cgltf_size p = 0; p < node->mesh->primitives_count; ++p) {
            const cgltf_primitive& prim = node->mesh->primitives[p];
            if (prim.type != cgltf_primitive_type_triangles) continue;
            const cgltf_accessor* pos = nullptr;
            for (cgltf_size a = 0; a < prim.attributes_count; ++a)
                if (prim.attributes[a].type == cgltf_attribute_type_position) pos = prim.attributes[a].data;
            if (pos == nullptr) continue;

            const cgltf_size count = prim.indices ? prim.indices->count : pos->count;
            for (cgltf_size t = 0; t + 2 < count; t += 3) {
                core::Vec3 v[3];
                for (int k = 0; k < 3; ++k) {
                    const cgltf_size idx = prim.indices ? cgltf_accessor_read_index(prim.indices, t + static_cast<cgltf_size>(k)) : t + static_cast<cgltf_size>(k);
                    float raw[3] = {0, 0, 0};
                    cgltf_accessor_read_float(pos, idx, raw, 3);
                    v[k] = toLeftHanded(world, raw);
                }
                const core::Vec3 n = core::normalize(core::cross(v[2] - v[0], v[1] - v[0]));
                model.vertices.push_back({v[0], n});
                model.vertices.push_back({v[2], n});
                model.vertices.push_back({v[1], n});
            }
        }
    }

    for (cgltf_size i = 0; i < data->nodes_count; ++i) {
        const int ji = jointIndexOfNode[i];
        if (ji < 0) continue;
        const cgltf_node* parent = data->nodes[i].parent;
        if (isJoint(parent)) model.joints[static_cast<size_t>(ji)].parent = jointIndexOfNode[static_cast<size_t>(parent - data->nodes)];
        if (model.joints[static_cast<size_t>(ji)].name == "head") model.head = model.joints[static_cast<size_t>(ji)].position;
    }
    cgltf_free(data);

    if (model.vertices.empty()) {
        error = "Modell enthält keine Dreiecke: " + path;
        return false;
    }
    model.boundsMin = model.boundsMax = model.vertices[0].position;
    for (const ModelVertex& v : model.vertices) {
        model.boundsMin = {std::fmin(model.boundsMin.x, v.position.x), std::fmin(model.boundsMin.y, v.position.y), std::fmin(model.boundsMin.z, v.position.z)};
        model.boundsMax = {std::fmax(model.boundsMax.x, v.position.x), std::fmax(model.boundsMax.y, v.position.y), std::fmax(model.boundsMax.z, v.position.z)};
    }
    out = std::move(model);
    return true;
}

}  // namespace assets
