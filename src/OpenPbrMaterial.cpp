#include "OpenPbrMaterial.h"

#include <cstdio>

using M = OpenPbrMaterial;

static const OpenPbrParameter kParameters[] = {
    {"Base", "base_weight", &M::base_weight, nullptr, 0.0f, 1.0f},
    {"Base", "base_color", nullptr, &M::base_color, 0.0f, 1.0f},
    {"Base", "base_metalness", &M::base_metalness, nullptr, 0.0f, 1.0f},
    {"Specular", "specular_roughness", &M::specular_roughness, nullptr, 0.0f, 1.0f},
    {"Emission", "emission_luminance", &M::emission_luminance, nullptr, 0.0f, 10.0f},
    {"Emission", "emission_color", nullptr, &M::emission_color, 0.0f, 1.0f},
};

std::span<const OpenPbrParameter> openPbrParameters()
{
    return kParameters;
}

bool setParameter(OpenPbrMaterial& material, const std::string& assignment)
{
    const std::size_t equals = assignment.find('=');
    const std::string name = assignment.substr(0, equals);
    const std::string value = equals == std::string::npos ? "" : assignment.substr(equals + 1);

    for (const OpenPbrParameter& p : openPbrParameters()) {
        if (name != p.name) continue;
        glm::vec3 v(0.0f);
        char extra = 0;   // catches anything left over after the numbers
        const int count = std::sscanf(value.c_str(), "%f,%f,%f%c", &v.x, &v.y, &v.z, &extra);
        if (p.number && count == 1 && value.find(',') == std::string::npos) {
            material.*p.number = v.x;
            return true;
        }
        if (p.color && count == 3) {
            material.*p.color = v;
            return true;
        }
        std::fprintf(stderr, "%s needs %s, not \"%s\"\n", p.name, p.number ? "a number" : "three numbers: r,g,b",
                     value.c_str());
        return false;
    }
    std::fprintf(stderr, "\"%s\" is not a parameter this viewer supports yet. It supports:\n", name.c_str());
    for (const OpenPbrParameter& p : openPbrParameters()) std::fprintf(stderr, "  %s\n", p.name);
    return false;
}

GpuMaterial toGpu(const OpenPbrMaterial& m)
{
    GpuMaterial g{};
    g.base_color = m.base_color;
    g.base_weight = m.base_weight;
    g.specular_color = m.specular_color;
    g.specular_weight = m.specular_weight;
    g.emission_color = m.emission_color;
    g.emission_luminance = m.emission_luminance;
    g.base_metalness = m.base_metalness;
    g.base_diffuse_roughness = m.base_diffuse_roughness;
    g.specular_roughness = m.specular_roughness;
    g.specular_roughness_anisotropy = m.specular_roughness_anisotropy;
    g.specular_ior = m.specular_ior;
    g.geometry_opacity = m.geometry_opacity;
    return g;
}
