// Shared by the image-based lighting compute shaders, pasted in with  #include "ibl_common.glsl".

const float PI = 3.14159265359;

// Direction through the centre of texel (x, y) of a cube map face, following OpenGL's cube map layout.
// Faces are numbered +X, -X, +Y, -Y, +Z, -Z, which is also the layer order of an imageCube.
vec3 cubeTexelDirection(int face, ivec2 texel, int size)
{
    vec2 st = (vec2(texel) + 0.5) / float(size) * 2.0 - 1.0;
    vec3 d;
    switch (face) {
    case 0:  d = vec3(1.0, -st.y, -st.x); break;
    case 1:  d = vec3(-1.0, -st.y, st.x); break;
    case 2:  d = vec3(st.x, 1.0, st.y); break;
    case 3:  d = vec3(st.x, -1.0, -st.y); break;
    case 4:  d = vec3(st.x, -st.y, 1.0); break;
    default: d = vec3(-st.x, -st.y, -1.0); break;
    }
    return normalize(d);
}

// Where a direction lands in an equirectangular panorama stored top row first. Same convention as the
// Khronos glTF Sample Renderer: v = 0 at the top of the sky; u runs around the horizon starting at -X.
vec2 directionToEquirectUV(vec3 d)
{
    return vec2(0.5 + 0.5 * atan(d.z, d.x) / PI, acos(clamp(d.y, -1.0, 1.0)) / PI);
}

// Hammersley points: spread more evenly than random numbers, so each sample removes more noise.
vec2 hammersley(uint i, uint count)
{
    uint bits = i;
    bits = (bits << 16u) | (bits >> 16u);
    bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
    bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
    bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
    bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
    return vec2(float(i) / float(count), float(bits) * 2.3283064365386963e-10);   // bits / 2^32
}

// A rotation that takes directions generated around +Z to directions around n.
mat3 basisAround(vec3 n)
{
    vec3 up = abs(n.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    vec3 t = normalize(cross(up, n));
    return mat3(t, cross(n, t), n);
}

// Cosine-weighted direction around +Z. Its probability density is cos(theta) / PI.
vec3 sampleCosine(vec2 xi)
{
    float cosTheta = sqrt(1.0 - xi.y);
    float sinTheta = sqrt(xi.y);
    float phi = 2.0 * PI * xi.x;
    return vec3(sinTheta * cos(phi), sinTheta * sin(phi), cosTheta);
}

// GGX-distributed half vector around +Z, for alpha = roughness^2. Its density is D_GGX * cos(theta).
vec3 sampleGgx(vec2 xi, float alpha)
{
    float a2 = alpha * alpha;
    float cosTheta = sqrt((1.0 - xi.y) / (1.0 + (a2 - 1.0) * xi.y));
    float sinTheta = sqrt(1.0 - cosTheta * cosTheta);
    float phi = 2.0 * PI * xi.x;
    return vec3(sinTheta * cos(phi), sinTheta * sin(phi), cosTheta);
}

// The same D and V terms as pbr.frag
float D_GGX(float NdotH, float alpha)
{
    float a2 = alpha * alpha;
    float f = NdotH * NdotH * (a2 - 1.0) + 1.0;
    return a2 / (PI * f * f);
}

float V_SmithGGXCorrelated(float NdotL, float NdotV, float alpha)
{
    float a2 = alpha * alpha;
    float ggxV = NdotL * sqrt(NdotV * NdotV * (1.0 - a2) + a2);
    float ggxL = NdotV * sqrt(NdotL * NdotL * (1.0 - a2) + a2);
    float sum = ggxV + ggxL;
    return sum > 0.0 ? 0.5 / sum : 0.0;
}

// Filtered importance sampling (Krivanek and Colbert): a sample that stands for a large solid angle reads a
// blurrier mip of the source, which removes most of the noise. Same formula as the Khronos Sample Renderer.
float sampleLod(float pdf, int sampleCount, float faceSize)
{
    return 0.5 * log2(6.0 * faceSize * faceSize / (float(sampleCount) * pdf));
}