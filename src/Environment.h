#pragma once
#include <glad/gl.h>
#include <glm/glm.hpp>

#include <string>

// Compute programs that turn an HDR panorama into the maps image-based lighting needs. Loaded once.
struct IblPrograms {
    GLuint equirectToCube = 0;
    GLuint irradiance = 0;
    GLuint prefilter = 0;
    GLuint brdfLut = 0;
};

struct Environment {
    GLuint cubemap = 0;       // the environment itself, with mips: drawn as the background, read by the filters
    GLuint irradiance = 0;    // diffuse light arriving from each direction's hemisphere
    GLuint prefiltered = 0;   // specular light per reflection direction, one roughness per mip
    int prefilteredMips = 0;
};

// The same light from every direction: used for the white furnace test.
Environment createUniformEnvironment(const glm::vec3& radiance, const IblPrograms& programs);

GLuint createBrdfLut(const IblPrograms& programs);

bool loadIblPrograms(IblPrograms& programs);
void destroyIblPrograms(IblPrograms& programs);

// Loads an equirectangular .hdr panorama and builds the cubemaps. Leaves env unchanged on failure.
bool loadEnvironment(const std::string& hdrPath, const IblPrograms& programs, Environment& env);

void destroyEnvironment(Environment& env);