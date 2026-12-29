#pragma once
#include <glad/gl.h>
#include <glm/glm.hpp>

#include <string>
#include <vector>

#include "OpenPbrMaterial.h"

struct Vertex {
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    glm::vec2 uv{0.0f};
    glm::vec4 tangent{1.0f, 0.0f, 0.0f, 1.0f};   // xyz = tangent, w = bitangent sign
};

// How a material's base colour alpha is used (glTF alphaMode)
enum class AlphaMode { Opaque, Mask, Blend };

// An OpenPBR material plus what glTF adds around it. Every texture slot always holds a valid texture (a 1x1
// default when the file has none), so the shader never needs to branch on "has texture".
struct Material {
    std::string name;
    OpenPbrMaterial openPbr;
    float normalScale = 1.0f;
    float occlusionStrength = 1.0f;
    bool doubleSided = false;
    AlphaMode alphaMode = AlphaMode::Opaque;
    float alphaCutoff = 0.5f;   // Mask: pixels with less alpha than this are not drawn
    GLuint baseColorTex = 0;
    GLuint metallicRoughnessTex = 0;
    GLuint normalTex = 0;
    GLuint occlusionTex = 0;
    GLuint emissiveTex = 0;
};

struct Primitive {
    GLuint vao = 0, vbo = 0, ebo = 0;
    GLsizei indexCount = 0;
    int material = -1;   // index into Model::materials, -1 = the glTF default material
    glm::vec3 center{0.0f};   // centre of its bounding box, in the mesh's own space: sorts blended draws
};

struct Draw {   // one primitive placed in the world by a node
    glm::mat4 world{1.0f};
    int primitive = 0;
};

struct Model {
    std::vector<Primitive> primitives;
    std::vector<Material> materials;
    Material defaultMaterial;
    std::vector<Draw> draws;
    std::vector<GLuint> textures;   // every texture the model owns, for cleanup
    glm::vec3 boundsMin{0.0f}, boundsMax{0.0f};
    glm::vec3 viewBoundsMin{0.0f}, viewBoundsMax{0.0f};   // what the camera frames: see loadModel
};

bool loadModel(const std::string& path, Model& model);   // .gltf or .glb, or "sphere" for the material test sphere
void destroyModel(Model& model);
