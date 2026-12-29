#version 460 core

in vec3 vWorldPos;
// With edge smoothing, a pixel can be partly covered while its centre lies outside the triangle. centroid takes
// these two from a covered spot instead, so that a normal at the rim never tips over to the far side.
centroid in vec3 vNormal;
centroid in vec4 vTangent;
in vec2 vUV;

layout(binding = 0) uniform sampler2D uBaseColorTex;          // sRGB texture
layout(binding = 1) uniform sampler2D uMetallicRoughnessTex;  // linear: G = roughness, B = metallic
layout(binding = 2) uniform sampler2D uNormalTex;             // linear, tangent space
layout(binding = 3) uniform sampler2D uOcclusionTex;          // linear: R = occlusion
layout(binding = 4) uniform sampler2D uEmissiveTex;           // sRGB texture
layout(binding = 5) uniform samplerCube uIrradianceMap;       // diffuse image-based lighting
layout(binding = 6) uniform samplerCube uPrefilteredMap;      // specular image-based lighting, roughness per mip
layout(binding = 7) uniform sampler2D uBrdfLut;               // split-sum scale (R) and bias (G)

// The OpenPBR parameters of every material in the model. Same layout as GpuMaterial in OpenPbrMaterial.h.
struct Material {
    vec3 base_color;
    float base_weight;
    vec3 specular_color;
    float specular_weight;
    vec3 emission_color;
    float emission_luminance;
    float base_metalness;
    float base_diffuse_roughness;
    float specular_roughness;
    float specular_roughness_anisotropy;
    float specular_ior;
    float geometry_opacity;
};
layout(std430, binding = 0) readonly buffer Materials { Material materials[]; };

layout(location = 3) uniform int uMaterial;   // which of them this draw uses
layout(location = 7) uniform float uNormalScale;
layout(location = 8) uniform float uOcclusionStrength;
layout(location = 9) uniform int uDebugView;

layout(location = 10) uniform vec3 uCameraPos;
layout(location = 11) uniform vec3 uSunDirection;    // unit vector from the surface towards the sun
layout(location = 12) uniform vec3 uSunIlluminance;  // colour x intensity
layout(location = 13) uniform vec3 uPointPosition;
layout(location = 14) uniform vec3 uPointIntensity;  // colour x intensity, falls off with 1 / distance^2
layout(location = 15) uniform float uEnvIntensity;
layout(location = 16) uniform mat3 uEnvRotation;
layout(location = 17) uniform int uPrefilteredMips;
layout(location = 18) uniform int uFurnaceTest;      // 1 = every material becomes white and non-emissive
layout(location = 19) uniform int uAlphaMode;        // 0 opaque, 1 mask, 2 blend: the glTF alphaMode
layout(location = 20) uniform float uAlphaCutoff;

out vec4 fragColor;

const float PI = 3.14159265359;

// Debug views, in the same order as the ImGui combo
const int VIEW_LIT = 0, VIEW_BASE_COLOR = 1, VIEW_METALLIC = 2, VIEW_ROUGHNESS = 3, VIEW_NORMAL = 4,
          VIEW_OCCLUSION = 5, VIEW_EMISSIVE = 6, VIEW_UV = 7, VIEW_DIFFUSE_IBL = 8, VIEW_SPECULAR_IBL = 9,
          VIEW_DIRECT = 10;
const int ALPHA_OPAQUE = 0, ALPHA_MASK = 1, ALPHA_BLEND = 2;

// ---------- BRDF terms (glTF 2.0 specification, Appendix B) ----------

// GGX / Trowbridge-Reitz normal distribution: how many microfacets face the half vector
float D_GGX(float NdotH, float alpha)
{
    float a2 = alpha * alpha;
    float f = NdotH * NdotH * (a2 - 1.0) + 1.0;
    return a2 / (PI * f * f);
}

// Height-correlated Smith visibility: shadowing and masking, with the 1 / (4 NdotL NdotV) folded in
float V_SmithGGXCorrelated(float NdotL, float NdotV, float alpha)
{
    float a2 = alpha * alpha;
    float ggxV = NdotL * sqrt(NdotV * NdotV * (1.0 - a2) + a2);
    float ggxL = NdotV * sqrt(NdotL * NdotL * (1.0 - a2) + a2);
    float sum = ggxV + ggxL;
    return sum > 0.0 ? 0.5 / sum : 0.0;
}

// Schlick's Fresnel approximation: reflectance rises towards 1 at grazing angles
vec3 F_Schlick(vec3 f0, float VdotH)
{
    return f0 + (1.0 - f0) * pow(clamp(1.0 - VdotH, 0.0, 1.0), 5.0);
}

// Light reflected towards the viewer from one light. radiance = light arriving at the surface.
vec3 shadeLight(vec3 n, vec3 v, vec3 l, vec3 radiance, vec3 baseColor, float metallic, float alpha)
{
    float NdotL = clamp(dot(n, l), 0.0, 1.0);
    if (NdotL <= 0.0) return vec3(0.0);

    vec3 h = l + v;
    float hLength = length(h);
    h = hLength > 1e-5 ? h / hLength : n;   // l == -v would give a zero half vector
    float NdotV = clamp(dot(n, v), 0.0, 1.0);
    float NdotH = clamp(dot(n, h), 0.0, 1.0);
    float VdotH = clamp(dot(v, h), 0.0, 1.0);

    float specular = D_GGX(NdotH, alpha) * V_SmithGGXCorrelated(NdotL, NdotV, alpha);
    vec3 diffuse = baseColor / PI;

    // Dielectrics: diffuse under a clear specular layer with f0 = 0.04 (index of refraction 1.5).
    vec3 dielectric = mix(diffuse, vec3(specular), F_Schlick(vec3(0.04), VdotH));
    // Metals: no diffuse; the specular reflection is tinted by the base colour.
    vec3 metal = F_Schlick(baseColor, VdotH) * specular;

    return mix(dielectric, metal, metallic) * radiance * NdotL;
}

// ---------- Image-based lighting ----------

// How much of the prefiltered environment a surface reflects, for reflectance f0 at normal incidence.
// Split sum (Karis) with the multiple-scattering energy compensation of Fdez-Aguera, exactly as the Khronos
// glTF Sample Renderer computes it: without the compensation, rough metals lose energy and look too dark.
vec3 iblFresnel(float NdotV, float roughness, vec3 f0)
{
    vec2 ab = texture(uBrdfLut, vec2(NdotV, roughness)).rg;
    vec3 fr = max(vec3(1.0 - roughness), f0) - f0;
    vec3 kS = f0 + fr * pow(1.0 - NdotV, 5.0);
    vec3 singleScatter = kS * ab.x + ab.y;

    float missingEnergy = 1.0 - (ab.x + ab.y);
    vec3 averageF = f0 + (1.0 - f0) / 21.0;
    vec3 multiScatter = missingEnergy * singleScatter * averageF / (1.0 - averageF * missingEnergy);
    return singleScatter + multiScatter;
}

// Light from the environment, returned as its diffuse and specular parts so each can be viewed on its own.
// diffuse + specular is exactly mix(dielectric, metal, metallic) with
//   dielectric = mix(diffuseLight x baseColor, specularLight, F_dielectric),  metal = F_metal x specularLight.
void imageBasedLight(vec3 n, vec3 v, vec3 baseColor, float metallic, float roughness,
                     out vec3 diffuse, out vec3 specular)
{
    float NdotV = clamp(dot(n, v), 0.0, 1.0);
    vec3 r = reflect(-v, n);
    vec3 diffuseLight = texture(uIrradianceMap, uEnvRotation * n).rgb;
    vec3 specularLight = textureLod(uPrefilteredMap, uEnvRotation * r, roughness * float(uPrefilteredMips - 1)).rgb;

    vec3 fDielectric = iblFresnel(NdotV, roughness, vec3(0.04));
    vec3 fMetal = iblFresnel(NdotV, roughness, baseColor);
    diffuse = (1.0 - metallic) * (1.0 - fDielectric) * diffuseLight * baseColor * uEnvIntensity;
    specular = mix(fDielectric, fMetal, metallic) * specularLight * uEnvIntensity;
}

// ---------- Material inputs ----------

vec3 shadingNormal()
{
    vec3 n = normalize(vNormal);
    vec3 t = normalize(vTangent.xyz - n * dot(n, vTangent.xyz));   // re-orthogonalise after interpolation
    vec3 b = cross(n, t) * vTangent.w;
    if (!gl_FrontFacing) { n = -n; t = -t; b = -b; }               // back faces of double-sided materials

    vec3 tangentNormal = texture(uNormalTex, vUV).xyz * 2.0 - 1.0;
    tangentNormal.xy *= uNormalScale;
    return normalize(mat3(t, b, n) * tangentNormal);
}

void main()
{
    Material m = materials[uMaterial];
    vec4 baseColor = vec4(m.base_weight * m.base_color, m.geometry_opacity) * texture(uBaseColorTex, vUV);
    vec4 mr = texture(uMetallicRoughnessTex, vUV);
    float metallic = clamp(m.base_metalness * mr.b, 0.0, 1.0);
    float roughness = clamp(m.specular_roughness * mr.g, 0.0, 1.0);
    float occlusion = 1.0 + uOcclusionStrength * (texture(uOcclusionTex, vUV).r - 1.0);
    vec3 emissive = m.emission_luminance * m.emission_color * texture(uEmissiveTex, vUV).rgb;
    float alpha = uAlphaMode == ALPHA_BLEND ? baseColor.a : 1.0;           // opaque and mask ignore alpha
    gl_SampleMask[0] = ~0;                                                 // cover every sample of the pixel ...
    if (uAlphaMode == ALPHA_MASK) {
        // ... except in cut-outs (leaves, fences, labels), which test the texture once per sample. The triangles'
        // own edges are smoothed by the GPU, but an edge drawn in a texture is up to us.
        int covered = 0;
        for (int i = 0; i < gl_NumSamples; ++i) {
            float a = m.geometry_opacity * texture(uBaseColorTex, interpolateAtSample(vUV, i)).a;
            if (a >= uAlphaCutoff) covered |= 1 << i;
        }
        if (covered == 0) discard;
        gl_SampleMask[0] = covered;
    }
    vec3 n = shadingNormal();
    if (uFurnaceTest == 1) {
        baseColor = vec4(1.0);
        emissive = vec3(0.0);
    }

    vec3 color;
    switch (uDebugView) {
    case VIEW_BASE_COLOR: color = baseColor.rgb; break;
    case VIEW_METALLIC:   color = vec3(metallic); break;
    case VIEW_ROUGHNESS:  color = vec3(roughness); break;
    case VIEW_NORMAL:     color = n * 0.5 + 0.5; break;
    case VIEW_OCCLUSION:  color = vec3(occlusion); break;
    case VIEW_EMISSIVE:   color = emissive; break;
    case VIEW_UV:         color = vec3(fract(vUV), 0.0); break;
    default: {   // Lit, and the three views of its light terms
        vec3 v = normalize(uCameraPos - vWorldPos);
        // Roughness 0 would make the GGX peak infinitely sharp for a point light, so clamp it slightly.
        float alpha = max(roughness, 0.045);
        alpha *= alpha;

        vec3 direct = shadeLight(n, v, uSunDirection, uSunIlluminance, baseColor.rgb, metallic, alpha);
        vec3 toPoint = uPointPosition - vWorldPos;
        float distance2 = max(dot(toPoint, toPoint), 1e-4);
        direct += shadeLight(n, v, toPoint * inversesqrt(distance2), uPointIntensity / distance2,
                             baseColor.rgb, metallic, alpha);

        // Light from the surroundings, dimmed where ambient occlusion says it cannot reach.
        vec3 diffuseIbl, specularIbl;
        imageBasedLight(n, v, baseColor.rgb, metallic, roughness, diffuseIbl, specularIbl);
        diffuseIbl *= occlusion;
        specularIbl *= occlusion;

        if (uDebugView == VIEW_DIFFUSE_IBL) color = diffuseIbl;
        else if (uDebugView == VIEW_SPECULAR_IBL) color = specularIbl;
        else if (uDebugView == VIEW_DIRECT) color = direct;
        else color = direct + diffuseIbl + specularIbl + emissive;
    } break;
    }

    fragColor = vec4(color, alpha);   // linear light; the tone-map pass turns it into display values
}