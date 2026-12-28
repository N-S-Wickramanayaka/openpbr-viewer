#version 460 core

in vec2 vNdc;

layout(binding = 0) uniform samplerCube uEnvironment;   // sharp environment
layout(binding = 1) uniform samplerCube uPrefiltered;   // blurred versions, for the background blur slider

layout(location = 0) uniform mat4 uInvViewRotProj;   // inverse of (projection x view rotation)
layout(location = 1) uniform mat3 uEnvRotation;
layout(location = 2) uniform float uIntensity;
layout(location = 3) uniform float uBlur;            // 0 = sharp, 1 = blurred like roughness 1
layout(location = 4) uniform int uPrefilteredMips;

out vec4 fragColor;

void main()
{
    // The point on the far plane under this pixel, seen from a camera at the origin, gives the view direction.
    vec4 farPoint = uInvViewRotProj * vec4(vNdc, 1.0, 1.0);
    vec3 direction = uEnvRotation * normalize(farPoint.xyz / farPoint.w);

    vec3 color = uBlur > 0.0
        ? textureLod(uPrefiltered, direction, uBlur * float(uPrefilteredMips - 1)).rgb
        : textureLod(uEnvironment, direction, 0.0).rgb;
    fragColor = vec4(color * uIntensity, 1.0);
}
