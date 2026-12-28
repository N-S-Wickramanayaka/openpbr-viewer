#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

struct OrbitCamera {
    glm::vec3 target{0.0f};
    float yaw = 0.0f;     // 0 = on the +Z side looking towards -Z, as the Khronos Sample Viewer starts
    float pitch = 0.0f;
    float radius = 3.0f;
    float fovY = glm::radians(45.0f);
    float sceneRadius = 1.0f;   // size of what we look at; sets the clip planes

    glm::vec3 position() const
    {
        return target + radius * glm::vec3(std::cos(pitch) * std::sin(yaw), std::sin(pitch),
                                           std::cos(pitch) * std::cos(yaw));
    }
    glm::mat4 view() const { return glm::lookAt(position(), target, glm::vec3(0.0f, 1.0f, 0.0f)); }
    glm::mat4 projection(float aspect) const
    {
        return glm::perspective(fovY, aspect, 0.01f * sceneRadius, 100.0f * sceneRadius);
    }

    // Frames a bounding box the way the Khronos Sample Viewer does (UserCamera.fitDistanceToExtents),
    // so both viewers start from the same view: looking along -Z at the box centre, far enough back that
    // the larger of the box's width and height fits on screen.
    void frame(const glm::vec3& boundsMin, const glm::vec3& boundsMax, float aspect)
    {
        const glm::vec3 size = boundsMax - boundsMin;
        const float maxAxisLength = std::max(size.x, size.y);
        const float yZoom = 0.5f * maxAxisLength / std::tan(0.5f * fovY);
        // The Sample Viewer approximates the horizontal field of view as fovY x aspect. Kept as it is,
        // because the point is to match its framing exactly.
        const float xZoom = 0.5f * maxAxisLength / std::tan(0.5f * fovY * aspect);

        target = 0.5f * (boundsMin + boundsMax);
        sceneRadius = std::max(0.5f * glm::length(size), 1e-3f);
        radius = std::max(xZoom, yZoom);
        if (!std::isfinite(radius) || radius <= 0.0f) radius = 1.0f;   // empty or flat model
        yaw = 0.0f;
        pitch = 0.0f;
    }

    // The Sample Viewer's URL parameters yaw=, pitch= (degrees) and distance= (zoom steps), applied
    // the way it applies them, so the same three numbers give the same view in both viewers.
    void applySampleViewerOffsets(float yawDegrees, float pitchDegrees, float distance)
    {
        yaw = -glm::radians(yawDegrees);   // its yaw turns the other way round from ours
        pitch = glm::clamp(glm::radians(pitchDegrees), -glm::half_pi<float>() + 0.01f,
                           glm::half_pi<float>() - 0.01f);
        radius *= std::pow(std::max(1.0f + 0.01f * distance, 1e-4f), 5.0f);
    }
};
