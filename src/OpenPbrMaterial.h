#pragma once
#include <glm/glm.hpp>

#include <span>
#include <string>

// Every parameter of OpenPBR Surface 1.1, with the specification's names and defaults.
// Colours are linear light. Lengths follow the specification's units, given in the comments.
struct OpenPbrMaterial {
    // Base
    float base_weight = 1.0f;
    glm::vec3 base_color{0.8f};
    float base_metalness = 0.0f;
    float base_diffuse_roughness = 0.0f;
    // Specular
    float specular_weight = 1.0f;
    glm::vec3 specular_color{1.0f};
    float specular_roughness = 0.3f;
    float specular_roughness_anisotropy = 0.0f;
    float specular_ior = 1.5f;
    // Transmission
    float transmission_weight = 0.0f;
    glm::vec3 transmission_color{1.0f};
    float transmission_depth = 0.0f;   // cm
    glm::vec3 transmission_scatter{0.0f};
    float transmission_scatter_anisotropy = 0.0f;
    float transmission_dispersion_scale = 0.0f;
    float transmission_dispersion_abbe_number = 20.0f;
    // Subsurface
    float subsurface_weight = 0.0f;
    glm::vec3 subsurface_color{0.8f};
    float subsurface_radius = 1.0f;    // cm
    glm::vec3 subsurface_radius_scale{1.0f, 0.5f, 0.25f};
    float subsurface_scatter_anisotropy = 0.0f;
    // Coat
    float coat_weight = 0.0f;
    glm::vec3 coat_color{1.0f};
    float coat_roughness = 0.0f;
    float coat_roughness_anisotropy = 0.0f;
    float coat_ior = 1.6f;
    float coat_darkening = 1.0f;
    // Fuzz
    float fuzz_weight = 0.0f;
    glm::vec3 fuzz_color{1.0f};
    float fuzz_roughness = 0.5f;
    // Thin film
    float thin_film_weight = 0.0f;
    float thin_film_thickness = 0.5f;  // micrometres
    float thin_film_ior = 1.4f;
    // Emission
    float emission_luminance = 0.0f;   // nits
    glm::vec3 emission_color{1.0f};
    // Geometry (the normals and tangents come from the mesh and its normal map)
    float geometry_opacity = 1.0f;
    bool geometry_thin_walled = false;
};

// Describes one parameter, so that the editor, the command line and later the file loader share one list.
struct OpenPbrParameter {
    const char* group;
    const char* name;
    float OpenPbrMaterial::*number;       // exactly one of these two is set: which member this is
    glm::vec3 OpenPbrMaterial::*color;
    float low, high;                      // slider range
};

// The parameters the shader uses so far. Each week adds more.
std::span<const OpenPbrParameter> openPbrParameters();

// Applies "name=0.5" or "name=0.9,0.6,0.3". Returns false after printing a message if it makes no sense.
bool setParameter(OpenPbrMaterial& material, const std::string& assignment);

// The parameters as pbr.frag reads them. Each vec3 is followed by a float, so that C++ and GLSL (std430) agree on
// where everything sits: in GLSL a vec3 starts on a multiple of 16 bytes.
struct GpuMaterial {
    glm::vec3 base_color;
    float base_weight;
    glm::vec3 specular_color;
    float specular_weight;
    glm::vec3 emission_color;
    float emission_luminance;
    float base_metalness;
    float base_diffuse_roughness;
    float specular_roughness;
    float specular_roughness_anisotropy;
    float specular_ior;
    float geometry_opacity;
    float unused[2];   // GLSL rounds the size up to a multiple of 16 too
};
static_assert(sizeof(GpuMaterial) == 80);

GpuMaterial toGpu(const OpenPbrMaterial& material);
