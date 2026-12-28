# Phase 1 guide: week 3 (project week 4) · prove it matches, then show it

This week closes Phase 1. The viewer gets debug views for each lighting term, repeatable screenshots from the command line, and a camera that frames models exactly as the Khronos glTF Sample Viewer does. Then you compare the two viewers pixel by pixel, fix what the comparison finds, and export the turntable for the Phase 1 post.

## Week plan

Five sessions, about 10 hours. Sessions 1 and 2 add the tools; Session 3 uses them for the comparison the roadmap asks for; Session 4 widens the comparison and fixes what it finds; Session 5 turns the result into a video and closes the phase.

| Session | Time | Goal | Checkpoint: stop when this is true |
| --- | --- | --- | --- |
| 1 | 2 h | Debug views for each lighting term; the Sample Viewer’s camera framing | Three new views split the lit image into its parts; DamagedHelmet opens front-on, framed as the Sample Viewer frames it |
| 2 | 2.5 h | Display target, screenshots, command line | `viewer --size 1280x720 --screenshot helmet.png` writes the image and quits; F12 saves what you see, without the UI |
| 3 | 2 h | Compare against the Khronos Sample Viewer | A heatmap and numbers for DamagedHelmet, with PSNR above about 35 dB |
| 4 | 2 h | Khronos test models and glTF alpha modes | Six models compared; AlphaBlendModeTest goes from 22 dB to above 40 dB |
| 5 | 1.5 h | Turntable, post, Phase 1 wrap-up | A 10-second MP4, an updated README, a `v0.1` tag and the devlog |

**Tested before writing:** the end state of every session was built and run on 28 December 2026, applying exactly the edits in this guide to the week 3 reference code. Every capture was compared against a local build of the Sample Viewer’s main branch (20 December 2026), rendered in headless Chrome at 1280 x 720. The expected numbers in Sessions 3 and 4 come from those runs. As before, the testing ran on Linux with Mesa, so the Windows-specific steps are untested.

## The comparison loop

![Diagram: Both viewers render the same view; a script measures the gap (The comparison loop · Sessions 3 and 4)](images/chart-7499e5f1e9f852e6.png)

+ Your viewer · viewer --size 1280x720 · --screenshot captures/ours/X.png · same model, camera and environment
+ Khronos Sample Viewer · private window, ?model=...&noUI · DevTools device toolbar: 1280 x 720, DPR 1 · Capture screenshot: reference/X.png
+ compare\_images.py (highlighted) · prints mean difference and PSNR · writes heatmap, strip and flicker GIF
+ Shape in the heatmap?
+ It matches · record the numbers
+ Find the term, fix it · --view diffuse / specular
+ Your viewer → compare\_images.py: ours.png
+ Khronos Sample Viewer → compare\_images.py: reference.png
+ compare\_images.py → Shape in the heatmap?
+ Shape in the heatmap? → It matches: no
+ Shape in the heatmap? → Find the term, fix it: yes
+ Find the term, fix it → Your viewer: capture again

Sessions 1 and 2 make both halves of the top row possible: a camera that frames like the Sample Viewer, and a screenshot from the command line. Session 3 runs the loop once on DamagedHelmet; Session 4 runs it on four test models, finds one that fails, and goes round the loop to fix it.

## Before you start

### 1. What “done” means this week

The roadmap’s Phase 1 is done when DamagedHelmet looks the same in your viewer as in the Khronos glTF Sample Viewer under the same environment. “Looks the same” is a claim; this week makes it a number. Both viewers render the same model, from the same camera, at the same size, and a short script measures the difference. Because Weeks 2 and 3 followed the Sample Renderer’s conventions, the two should agree within a couple of levels out of 255.

The last open roadmap item for Phase 1, debug views for each lighting term, is Session 1.

**The optional shadow map: skip it for now.** The Sample Viewer draws no shadows, so a shadow would break the comparison that is this week’s point, and image-based lighting already darkens crevices through ambient occlusion. Shadows matter once there is a scene with a ground plane, which is Phase 6’s hero still life; revisit them then if the scene needs one.

### 2. Tools you need

- **Python 3 with Pillow and NumPy** for the comparison script (Session 3): `pip install pillow numpy`. If you use Anaconda, both are already installed.
- **Chrome or Edge** to run the web Sample Viewer and capture its screenshots (Session 3).
- **ffmpeg** to turn the turntable frames into a video (Session 5): on Windows `winget install Gyan.FFmpeg`, then open a new terminal; on Arch `sudo pacman -S ffmpeg`.

### 3. Check for `stb_image_write.h`

Screenshots are written with stb\_image\_write, the PNG writer that sits beside stb\_image. Look in `external/stb/`. If `stb_image_write.h` is not there, download it next to `stb_image.h` from the stb repository, pinned to one commit:

```
https://raw.githubusercontent.com/nothings/stb/21866938dc8288aec83f31bb02e655a0d3847cd7/stb_image_write.h
```

The existing `stb` target in `cmake/Dependencies.cmake` already adds that folder to the include path, so nothing else changes in CMake for it.

### 4. Where the code goes this week

| File | Session | What changes |
| --- | --- | --- |
| `assets/shaders/pbr.frag` | 1, 4 | Image-based light split into its diffuse and specular parts; alpha modes |
| `src/Camera.h` | 1 | Replaced: framing that matches the Sample Viewer, and its yaw, pitch and distance parameters |
| `src/Model.h`, `src/Model.cpp` | 1, 4 | Framing bounds; alpha mode and cutoff; each part’s centre |
| `src/RenderTarget.h`, `src/RenderTarget.cpp` | 2 | New: replace `HdrTarget`, now used for two targets |
| `src/Screenshot.h`, `src/Screenshot.cpp` | 2 | New: saves a texture as a PNG |
| `src/Options.h`, `src/Options.cpp` | 2, 5 | New: command-line options |
| `src/main.cpp` | 1, 2, 4, 5 | Wiring for all of the above |
| `tools/compare_images.py` | 3 | New: numbers, heatmap and flicker GIF from two images |
| `cmake/Assets.cmake` | 4 | Four Khronos test models |

## Session 1: lighting-term views and the Sample Viewer’s framing (about 2 hours)

Two small features that the rest of the week stands on. The new views let you see which part of the lighting a difference comes from. The new framing makes your viewer open every model at exactly the view the Sample Viewer opens it at, so the two can be compared without lining anything up by hand.

### 1. Split the lit image into its terms

The existing views show material inputs: base colour, roughness, normals. The three new ones show light: the diffuse part of the image-based light, its specular part, and the sun and point light together. They are light values, so exposure and tone mapping apply to them as they do to Lit, and Lit is exactly their sum plus emission.

The split is plain algebra on last week’s code. `mix(dielectric, metal, metallic)` with `dielectric = mix(D x baseColor, S, Fd)` and `metal = Fm x S` expands to

```
diffuse  = (1 - metallic) x (1 - Fd) x D x baseColor
specular = ((1 - metallic) x Fd + metallic x Fm) x S
```

where D is the irradiance, S the prefiltered specular light, and Fd and Fm the split-sum Fresnel terms for dielectric and metal.

In `assets/shaders/pbr.frag`:

1. Extend the view constants:

```glsl
const int VIEW_LIT = 0, VIEW_BASE_COLOR = 1, VIEW_METALLIC = 2, VIEW_ROUGHNESS = 3, VIEW_NORMAL = 4,
          VIEW_OCCLUSION = 5, VIEW_EMISSIVE = 6, VIEW_UV = 7, VIEW_DIFFUSE_IBL = 8, VIEW_SPECULAR_IBL = 9,
          VIEW_DIRECT = 10;
```

2. Replace `imageBasedLight` with a version that returns the two parts:

```glsl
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
```

3. Replace the `default:` branch of the switch in `main`:

```glsl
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
```

### 2. Replace `src/Camera.h`: frame like the Sample Viewer

The Sample Viewer’s starting view (its `UserCamera.resetView`) works like this. The camera sits on the +Z side looking towards -Z, at the centre of the scene’s extents. It backs off until the larger of the extents’ width and height fits the 45-degree field of view. Two details make it differ from our week 2 framing, and both have to be copied for the images to line up:

- **The extents are not the bounding box.** For each primitive it takes the box, then the cube around the box’s bounding sphere. A sphere looks the same from every side, so a model stays on screen however it is turned, at the cost of a wide margin.
- **It approximates the horizontal field of view as fovY x aspect.** That is not the true horizontal angle, but it only matters for windows taller than they are wide, and it is kept so both viewers agree.

The Sample Viewer also takes `yaw`, `pitch` and `distance` from its URL. `applySampleViewerOffsets` applies them its way: its yaw turns the other way round from ours, and distance is a zoom step through `(1 + 0.01 x distance)^5`. Session 2 connects it to the command line.

```cpp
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
```

### 3. Record the framing extents in the model

In `src/Model.h`, add a second pair of bounds to `Model`:

```cpp
    glm::vec3 boundsMin{0.0f}, boundsMax{0.0f};
    glm::vec3 viewBoundsMin{0.0f}, viewBoundsMax{0.0f};   // what the camera frames: see loadModel
};
```

In `src/Model.cpp`, `loadModel` already transforms the eight corners of each primitive’s box. Keep each primitive’s box separately and grow the framing cube from it. First, below the `lo`/`hi` declaration:

```cpp
    glm::vec3 lo(std::numeric_limits<float>::max()), hi(std::numeric_limits<float>::lowest());
    glm::vec3 viewLo = lo, viewHi = hi;
```

Then replace the corner loop and the two lines after the node loop with:

```cpp
                if (attr.type != cgltf_attribute_type_position || !attr.data->has_min || !attr.data->has_max) continue;
                glm::vec3 boxLo(std::numeric_limits<float>::max()), boxHi(std::numeric_limits<float>::lowest());
                for (int c = 0; c < 8; ++c) {
                    const glm::vec3 boxCorner((c & 1) ? attr.data->max[0] : attr.data->min[0],
                                           (c & 2) ? attr.data->max[1] : attr.data->min[1],
                                           (c & 4) ? attr.data->max[2] : attr.data->min[2]);
                    const glm::vec3 w = glm::vec3(world * glm::vec4(boxCorner, 1.0f));
                    boxLo = glm::min(boxLo, w);
                    boxHi = glm::max(boxHi, w);
                }
                lo = glm::min(lo, boxLo);
                hi = glm::max(hi, boxHi);

                // The Khronos Sample Viewer frames the cube around each primitive's bounding sphere, not the
                // box itself. It leaves a margin and keeps the model on screen however it turns. Recorded
                // separately so our camera can frame exactly the same way.
                const glm::vec3 center = 0.5f * (boxLo + boxHi);
                const float radius = glm::length(boxHi - center);
                viewLo = glm::min(viewLo, center - radius);
                viewHi = glm::max(viewHi, center + radius);
            }
        }
    }
    model.boundsMin = lo;
    model.boundsMax = hi;
    model.viewBoundsMin = viewLo;
    model.viewBoundsMax = viewHi;
```

### 4. Update `src/main.cpp`

1. `openModel` needs the window’s shape to frame: add a `float aspect` parameter, and replace `camera.frame(center, radius);` with `camera.frame(model.viewBoundsMin, model.viewBoundsMax, aspect);`. Keep `center` and `radius`; the lights still use them.
2. The first `openModel` runs before the loop, so read the window size first:

```cpp
    int width = 0, height = 0;
    glfwGetFramebufferSize(window, &width, &height);

    OrbitCamera camera;
    Lights lights;
    Model model;
    const std::string startModel = argc > 1 ? argv[1] : ASSET_DIR "models/DamagedHelmet.glb";
    if (!openModel(startModel, model, camera, lights, float(width) / float(height))) return EXIT_FAILURE;
```

3. At the top of the loop, `width` and `height` now already exist, so drop their declaration and compute the aspect once:

```cpp
        glfwGetFramebufferSize(window, &width, &height);
        if (width == 0 || height == 0) {
            glfwWaitEvents();
            continue;
        }
        const float aspect = float(width) / float(height);
        if (!g_droppedFile.empty()) {
            if (endsWith(g_droppedFile, ".hdr")) loadEnvironment(g_droppedFile, iblPrograms, environment);
            else openModel(g_droppedFile, model, camera, lights, aspect);
            g_droppedFile.clear();
        }
```

4. The model buttons, the View list and a Reset view button:

```cpp
        if (ImGui::Button("DamagedHelmet"))
            openModel(ASSET_DIR "models/DamagedHelmet.glb", model, camera, lights, aspect);
        ImGui::SameLine();
        if (ImGui::Button("MetalRoughSpheres"))
            openModel(ASSET_DIR "models/MetalRoughSpheres.glb", model, camera, lights, aspect);
        ImGui::Combo("View", &debugView,
                     "Lit\0Base colour\0Metallic\0Roughness\0Normal\0Occlusion\0Emissive\0UV\0"
                     "Diffuse light (IBL)\0Specular light (IBL)\0Sun and point light\0");
        ImGui::SeparatorText("Camera");
        if (ImGui::Button("Reset view")) camera.frame(model.viewBoundsMin, model.viewBoundsMax, aspect);
```

5. Use `aspect` in the two `camera.projection(float(width) / float(height))` calls: `camera.projection(aspect)`.
6. In the tone-map pass, the three new views are light, so they get exposure and tone mapping like Lit:

```cpp
        const bool lightView = debugView == 0 || debugView >= 8;    // light: exposure and tone mapping apply
        const bool colourView = debugView == 1 || debugView == 6;   // base colour and emissive are colours
        const int mode = lightView ? 0 : (colourView ? 1 : 2);
```

### 5. Check

- **Framing.** DamagedHelmet opens straight on, centred, with a wide margin: the helmet fills a little under two thirds of the window’s height. MetalRoughSpheres opens face-on with its labels readable. This front view is less flattering than the old three-quarter one; Session 5 chooses the hero angle.
- **Reset view** returns there after you orbit and zoom.
- **Diffuse light (IBL)** is dim on DamagedHelmet, because most of it is metal and metal has no diffuse; only its few non-metal parts show up. **Specular light (IBL)** carries most of the image. **Sun and point light** is black until you tick the checkbox of the same name. Lit equals the two IBL views plus the glowing HUD.
- Exposure changes all three views; the material views ignore it, as before.

Commit: `git commit -am "Light-term views and Sample Viewer framing"`.

**Checkpoint:** the three light views add up to Lit, and models open front-on with the Sample Viewer’s margin.

## Session 2: display target, screenshots and command-line options (about 2.5 hours)

A comparison is only worth something if anyone can repeat it, you included, a month from now. This session makes every capture setting a command-line option and makes screenshots exact: the image saved is the image rendered, at a size you choose, without the UI.

### 1. Why an 8-bit display target

Today the tone-map pass writes straight into the window, and ImGui draws on top. Reading the window back for a screenshot has three problems: the UI is in it, the window can never be larger than the screen, and on some systems pixels covered by another window come back undefined.

The fix is one more offscreen target. The tone-map pass writes into an 8-bit texture, the display target, and that texture is what gets saved. A blit then copies it into the window, scaled down to fit and with black bars if the shapes differ, and ImGui draws over the window only. The render size is now independent of the window: `--size 3840x2160` renders 4K on a 1080p laptop, shown scaled down.

The tone-map shader needs no change: it still writes display-ready sRGB values, just into a texture instead of the window.

### 2. Replace `HdrTarget` with `RenderTarget`

The HDR target and the display target differ only in format and in whether they need depth, so the old code generalises into one type. Delete `src/HdrTarget.h` and `src/HdrTarget.cpp`, and add:

`src/RenderTarget.h`:

```cpp
#pragma once
#include <glad/gl.h>

// An offscreen framebuffer: one colour texture and, optionally, a depth buffer.
// The scene renders into a 16-bit float one in linear light; the tone-map pass writes display-ready
// 8-bit colour into a second one, which is shown in the window and saved by screenshots.
struct RenderTarget {
    GLuint fbo = 0;
    GLuint color = 0;
    GLuint depth = 0;   // 0 when created without depth
    int width = 0;
    int height = 0;
};

// Creates the target, or recreates it when the size changed. Cheap to call every frame.
void resizeRenderTarget(RenderTarget& target, int width, int height, GLenum colorFormat, bool withDepth,
                        const char* label);
void destroyRenderTarget(RenderTarget& target);
```

`src/RenderTarget.cpp`:

```cpp
#include "RenderTarget.h"

#include <cstdio>
#include <string>

void destroyRenderTarget(RenderTarget& target)
{
    glDeleteFramebuffers(1, &target.fbo);   // deleting 0 is a no-op, so this is safe on a fresh target
    glDeleteTextures(1, &target.color);
    glDeleteTextures(1, &target.depth);
    target = RenderTarget{};
}

void resizeRenderTarget(RenderTarget& target, int width, int height, GLenum colorFormat, bool withDepth,
                        const char* label)
{
    if (target.fbo && target.width == width && target.height == height) return;
    destroyRenderTarget(target);
    target.width = width;
    target.height = height;
    const std::string name = label;

    glCreateTextures(GL_TEXTURE_2D, 1, &target.color);
    glTextureStorage2D(target.color, 1, colorFormat, width, height);
    glTextureParameteri(target.color, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTextureParameteri(target.color, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTextureParameteri(target.color, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(target.color, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glObjectLabel(GL_TEXTURE, target.color, -1, (name + " colour").c_str());

    glCreateFramebuffers(1, &target.fbo);
    glNamedFramebufferTexture(target.fbo, GL_COLOR_ATTACHMENT0, target.color, 0);
    if (withDepth) {
        glCreateTextures(GL_TEXTURE_2D, 1, &target.depth);
        glTextureStorage2D(target.depth, 1, GL_DEPTH_COMPONENT32F, width, height);
        glObjectLabel(GL_TEXTURE, target.depth, -1, (name + " depth").c_str());
        glNamedFramebufferTexture(target.fbo, GL_DEPTH_ATTACHMENT, target.depth, 0);
    }
    glObjectLabel(GL_FRAMEBUFFER, target.fbo, -1, (name + " target").c_str());

    if (glCheckNamedFramebufferStatus(target.fbo, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::fprintf(stderr, "%s framebuffer is incomplete\n", label);
    }
}
```

### 3. Add `src/Screenshot.h` and `src/Screenshot.cpp`

`glGetTextureImage` copies a texture back into memory. Two details: RGB rows of an odd width are not a multiple of 4 bytes, so the pack alignment must be 1, and OpenGL’s first row is the bottom of the image while PNG’s is the top, so stb flips the rows as it writes.

```cpp
#pragma once
#include <glad/gl.h>

#include <string>

// Saves an 8-bit RGBA texture as a PNG file, creating missing folders. Returns false on failure.
bool saveScreenshot(GLuint texture, int width, int height, const std::string& path);

// A file name made from the current time, such as screenshots/viewer-2026-12-28-153012.png
std::string timestampedScreenshotPath();
```

```cpp
#include "Screenshot.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION   // in exactly one .cpp file
#include <stb_image_write.h>

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <system_error>
#include <vector>

bool saveScreenshot(GLuint texture, int width, int height, const std::string& path)
{
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);   // rows of RGB bytes are not a multiple of 4 wide
    glGetTextureImage(texture, 0, GL_RGB, GL_UNSIGNED_BYTE, static_cast<GLsizei>(pixels.size()), pixels.data());

    const std::filesystem::path file(path);
    std::error_code error;
    if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path(), error);

    stbi_flip_vertically_on_write(1);   // OpenGL's first row is the bottom of the image, PNG's is the top
    if (!stbi_write_png(path.c_str(), width, height, 3, pixels.data(), width * 3)) {
        std::fprintf(stderr, "Cannot write %s\n", path.c_str());
        return false;
    }
    std::printf("Saved %s (%d x %d)\n", std::filesystem::absolute(file, error).string().c_str(), width, height);
    return true;
}

std::string timestampedScreenshotPath()
{
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char name[64];
    std::strftime(name, sizeof(name), "screenshots/viewer-%Y-%m-%d-%H%M%S.png", &local);
    return name;
}
```

Relative paths such as `screenshots/` are relative to the folder the viewer runs in: the build folder when you start it from Visual Studio or CLion, wherever your terminal is otherwise. The full path is printed after every save.

### 4. Add `src/Options.h` and `src/Options.cpp`

Every setting a capture depends on gets an option, and the camera options mean exactly what the Sample Viewer’s URL parameters mean, so one set of numbers reproduces a view in both viewers. Anything without `--` in front is the model to open, so `viewer model.glb` still works.

```cpp
#pragma once
#include <string>

// Settings from the command line. Every capture setting has one, so a screenshot can be repeated exactly.
struct Options {
    std::string modelPath;         // empty: DamagedHelmet
    std::string environmentPath;   // empty: Cannon Exterior
    int width = 1280;              // render size, and the window's starting size
    int height = 720;
    bool sizeGiven = false;        // --size given: render at that size even if the window is smaller
    float yawDegrees = 0.0f;       // camera offsets, same meaning as the Sample Viewer's URL parameters
    float pitchDegrees = 0.0f;
    float distance = 0.0f;
    float exposureEV = 0.0f;
    int toneMapper = 0;            // 0 Khronos PBR Neutral, 1 ACES, 2 none
    float backgroundBlur = 0.6f;   // the Sample Viewer's default
    bool showBackground = true;
    int view = 0;                  // index into the View list
    std::string screenshotPath;    // set: render one frame, save it, quit
};

// Returns false after printing a message when the arguments are wrong or --help was given.
bool parseOptions(int argc, char** argv, Options& options);
```

```cpp
#include "Options.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

// Same order as the View list in the UI and the VIEW_ constants in pbr.frag.
const char* const kViewNames[] = {"lit",       "basecolor", "metallic", "roughness", "normal", "occlusion",
                                  "emissive",  "uv",        "diffuse",  "specular",  "direct"};
const char* const kToneMapperNames[] = {"neutral", "aces", "none"};

void printUsage()
{
    std::printf(
        "usage: viewer [model.glb] [options]\n"
        "  --env FILE.hdr        environment (default: Cannon_Exterior.hdr)\n"
        "  --size WxH            render size, e.g. 1280x720 (default: the window size)\n"
        "  --yaw DEG             orbit around the model, as the Sample Viewer's yaw= parameter\n"
        "  --pitch DEG           orbit up or down, as its pitch= parameter\n"
        "  --distance N          zoom, as its distance= parameter (positive = further away)\n"
        "  --exposure EV         exposure in stops (default 0)\n"
        "  --tonemap NAME        neutral, aces or none (default neutral)\n"
        "  --blur X              background blur from 0 to 1 (default 0.6)\n"
        "  --no-background       black background\n"
        "  --view NAME           lit, basecolor, metallic, roughness, normal, occlusion, emissive,\n"
        "                        uv, diffuse, specular or direct (default lit)\n"
        "  --screenshot FILE     render one frame, save it as a PNG and quit\n");
}

bool toFloat(const char* text, float& out)
{
    char* end = nullptr;
    out = std::strtof(text, &end);
    return end != text && *end == '\0';
}

// "1280x720" -> 1280, 720
bool toSize(const char* text, int& width, int& height)
{
    char* end = nullptr;
    const long w = std::strtol(text, &end, 10);
    if (end == text || (*end != 'x' && *end != 'X')) return false;
    const char* second = end + 1;
    const long h = std::strtol(second, &end, 10);
    if (end == second || *end != '\0' || w < 1 || h < 1 || w > 16384 || h > 16384) return false;
    width = static_cast<int>(w);
    height = static_cast<int>(h);
    return true;
}

template <size_t N>
int indexOf(const char* const (&names)[N], const char* name)
{
    for (size_t i = 0; i < N; ++i)
        if (std::strcmp(names[i], name) == 0) return static_cast<int>(i);
    return -1;
}

}   // namespace

bool parseOptions(int argc, char** argv, Options& options)
{
    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        if (std::strcmp(arg, "--help") == 0 || std::strcmp(arg, "-h") == 0) {
            printUsage();
            return false;
        }
        if (std::strcmp(arg, "--no-background") == 0) {
            options.showBackground = false;
            continue;
        }
        if (std::strncmp(arg, "--", 2) != 0) {   // anything without -- is the model to open
            options.modelPath = arg;
            continue;
        }
        if (i + 1 >= argc) {
            std::fprintf(stderr, "%s needs a value\n", arg);
            printUsage();
            return false;
        }
        const char* value = argv[++i];
        bool ok = true;
        if (std::strcmp(arg, "--env") == 0) {
            options.environmentPath = value;
        } else if (std::strcmp(arg, "--size") == 0) {
            ok = toSize(value, options.width, options.height);
            options.sizeGiven = ok;
        } else if (std::strcmp(arg, "--yaw") == 0) {
            ok = toFloat(value, options.yawDegrees);
        } else if (std::strcmp(arg, "--pitch") == 0) {
            ok = toFloat(value, options.pitchDegrees);
        } else if (std::strcmp(arg, "--distance") == 0) {
            ok = toFloat(value, options.distance);
        } else if (std::strcmp(arg, "--exposure") == 0) {
            ok = toFloat(value, options.exposureEV);
        } else if (std::strcmp(arg, "--blur") == 0) {
            ok = toFloat(value, options.backgroundBlur) && options.backgroundBlur >= 0.0f &&
                 options.backgroundBlur <= 1.0f;
        } else if (std::strcmp(arg, "--tonemap") == 0) {
            options.toneMapper = indexOf(kToneMapperNames, value);
            ok = options.toneMapper >= 0;
        } else if (std::strcmp(arg, "--view") == 0) {
            options.view = indexOf(kViewNames, value);
            ok = options.view >= 0;
        } else if (std::strcmp(arg, "--screenshot") == 0) {
            options.screenshotPath = value;
        } else {
            std::fprintf(stderr, "Unknown option %s\n", arg);
            printUsage();
            return false;
        }
        if (!ok) {
            std::fprintf(stderr, "Bad value for %s: %s\n", arg, value);
            printUsage();
            return false;
        }
    }
    return true;
}
```

A library such as CLI11 or cxxopts would do this in fewer lines. For about a dozen flags a hand-written loop is shorter than learning a library’s conventions, and it adds no dependency.

### 5. Build files

In `CMakeLists.txt`, replace `src/HdrTarget.cpp` and add the new files:

```cmake
add_executable(viewer
    src/main.cpp
    src/Environment.cpp
    src/Model.cpp
    src/Options.cpp
    src/RenderTarget.cpp
    src/Screenshot.cpp
    src/Shader.cpp
    src/Texture.cpp
)
```

Add `screenshots/` to `.gitignore`.

### 6. Update `src/main.cpp`

1. Includes: add `#include <algorithm>` above `<cmath>`, and replace `"HdrTarget.h"` with the three new headers:

```cpp
#include "Camera.h"
#include "Environment.h"
#include "Model.h"
#include "Options.h"
#include "RenderTarget.h"
#include "Screenshot.h"
#include "Shader.h"
```

2. The background blur now starts where the Sample Viewer’s does. In `EnvironmentSettings`: `float backgroundBlur = 0.6f;   // the Khronos Sample Viewer blurs its background by default too`.
3. Parse the options first thing in `main`:

```cpp
int main(int argc, char** argv)
{
    Options options;
    if (!parseOptions(argc, argv, options)) return EXIT_FAILURE;
    const bool capturing = !options.screenshotPath.empty();
```

4. Replace the two lines that create the window. The window starts at the render size but never bigger than the screen:

```cpp
    // The window starts at the render size, shrunk to fit the screen if it is too big. A render size larger
    // than the screen still renders at full size and is shown scaled down.
    int areaX = 0, areaY = 0, areaW = 0, areaH = 0;
    glfwGetMonitorWorkarea(glfwGetPrimaryMonitor(), &areaX, &areaY, &areaW, &areaH);
    float fit = 1.0f;
    if (areaW > 0 && areaH > 0)
        fit = std::min({1.0f, 0.9f * float(areaW) / float(options.width), 0.9f * float(areaH) / float(options.height)});
    GLFWwindow* window = glfwCreateWindow(int(float(options.width) * fit), int(float(options.height) * fit),
                                          "OpenPBR Viewer", nullptr, nullptr);
```

5. Captures do not wait for the display: `glfwSwapInterval(capturing ? 0 : 1);   // captures run as fast as they can`.
6. The starting environment can come from `--env`:

```cpp
    const std::string startEnvironment =
        options.environmentPath.empty() ? ASSET_DIR "environments/Cannon_Exterior.hdr" : options.environmentPath;
    if (!loadEnvironment(startEnvironment, iblPrograms, environment)) return EXIT_FAILURE;
```

7. Below `EnvironmentSettings envSettings;`:

```cpp
    envSettings.backgroundBlur = options.backgroundBlur;
    envSettings.showBackground = options.showBackground;
```

8. Replace everything from Session 1’s `int width = 0, height = 0;` down to `bool vsync = true;`. The render size comes from `--size` when it was given, from the window otherwise:

```cpp
    // The render size is the window's size, unless --size fixed it so captures come out the same every time.
    auto renderSize = [&](int& width, int& height) {
        if (options.sizeGiven) {
            width = options.width;
            height = options.height;
        } else {
            glfwGetFramebufferSize(window, &width, &height);
        }
    };
    int width = 0, height = 0;
    renderSize(width, height);

    OrbitCamera camera;
    Lights lights;
    Model model;
    const std::string startModel = options.modelPath.empty() ? ASSET_DIR "models/DamagedHelmet.glb" : options.modelPath;
    if (!openModel(startModel, model, camera, lights, float(width) / float(height))) return EXIT_FAILURE;
    camera.applySampleViewerOffsets(options.yawDegrees, options.pitchDegrees, options.distance);

    RenderTarget hdr, display;
    int debugView = options.view;
    int toneMapper = options.toneMapper;
    float exposureEV = options.exposureEV;
    bool vsync = !capturing;
    bool screenshotRequested = false;
```

9. At the top of the loop, the window’s size and the render size are now two things:

```cpp
        int windowW = 0, windowH = 0;
        glfwGetFramebufferSize(window, &windowW, &windowH);
        if (windowW == 0 || windowH == 0) {
            glfwWaitEvents();
            continue;
        }
        renderSize(width, height);
        const float aspect = float(width) / float(height);
```

10. Below the View list, the screenshot button and the F12 key:

```cpp
        if (ImGui::Button("Save screenshot (F12)") || ImGui::IsKeyPressed(ImGuiKey_F12, false)) screenshotRequested = true;
        ImGui::SameLine();
        ImGui::TextDisabled("%d x %d", width, height);
```

11. In the scene pass, `resizeHdrTarget(hdr, width, height);` becomes `resizeRenderTarget(hdr, width, height, GL_RGBA16F, true, "HDR");`.
12. The tone-map pass draws into the display target. Replace its first lines, down to `glDisable(GL_DEPTH_TEST);`:

```cpp
        // ---- Tone-map pass: HDR target -> display target (8-bit, ready to show or save) ----
        glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, -1, "Tone map");
        resizeRenderTarget(display, width, height, GL_RGBA8, false, "Display");
        glBindFramebuffer(GL_FRAMEBUFFER, display.fbo);
        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);
```

13. After the tone-map pass’s `glPopDebugGroup();` and before `ImGui::Render();`, save captures and present:

```cpp
        // ---- Captures: read the display target, which holds exactly what is shown, without the UI ----
        if (!options.screenshotPath.empty()) {
            saveScreenshot(display.color, width, height, options.screenshotPath);
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }
        if (screenshotRequested) {
            saveScreenshot(display.color, width, height, timestampedScreenshotPath());
            screenshotRequested = false;
        }

        // ---- Present: copy the display target into the window, scaled to fit with bars if the shapes differ ----
        const float scale = std::min(float(windowW) / float(width), float(windowH) / float(height));
        const int shownW = int(float(width) * scale), shownH = int(float(height) * scale);
        const int x0 = (windowW - shownW) / 2, y0 = (windowH - shownH) / 2;
        const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, windowW, windowH);
        glClearNamedFramebufferfv(0, GL_COLOR, 0, black);
        glBlitNamedFramebuffer(display.fbo, 0, 0, 0, width, height, x0, y0, x0 + shownW, y0 + shownH,
                               GL_COLOR_BUFFER_BIT, GL_LINEAR);
```

14. At shutdown, `destroyHdrTarget(hdr);` becomes `destroyRenderTarget(hdr);` and `destroyRenderTarget(display);`.

ImGui keeps drawing into the window after the blit, because `ImGui_ImplOpenGL3_RenderDrawData` draws into whatever framebuffer is bound, and the present step left framebuffer 0 bound.

### 7. Check

The viewer now takes arguments. In Visual Studio set them under the project’s Debug properties (Command Arguments), in CLion under Run > Edit Configurations > Program arguments, or run it from a terminal. The commands in this guide write `viewer` for short and use paths relative to the repository root, so run them from there: `.\build\release\viewer.exe` on Windows, `./build/release/viewer` on Arch (the folder name follows your CMake preset).

- `viewer --help` prints the usage; `viewer --tonemap foo` prints “Bad value for --tonemap: foo” and quits.
- `viewer --size 1280x720 --screenshot shots/helmet.png` opens, closes again within a second or two and prints the saved path. The PNG is exactly 1280 x 720, has no UI, and has the blurred background.
- Run it twice: the two files should be identical. `certutil -hashfile shots\helmet.png SHA256` on Windows or `sha256sum` on Arch shows it.
- Without arguments, F12 saves into `screenshots/`, and the file matches the window minus the UI.
- `viewer --size 3840x2160` opens a smaller window showing a scaled-down 4K render; the label beside the screenshot button says 3840 x 2160. Resize the window to a tall shape: the image keeps its shape, with black bars.
- `viewer --view specular --exposure 1 --no-background --screenshot shots/spec.png` saves the specular term, one stop brighter, on black.

Commit: `git add` the new files, then `git commit -am "Display target, screenshots, command-line options"`.

**Checkpoint:** one command line renders and saves a 1280 x 720 image and quits, and two runs give identical files.

## Session 3: capturing the Sample Viewer and comparing (about 2 hours)

This is the session the roadmap's "done when" asks for. Both viewers render DamagedHelmet from the same camera at the same size, and a script measures how far apart the two images are and shows where.

Keep the captures together in a `captures/` folder at the top of the repository (`captures/ours/`, `captures/reference/`, `captures/compare/`) and add `captures/` to `.gitignore`: they are generated files and can be recreated at any time. The images you want to keep go into `docs/media/` in Session 5.

### 1. Capture the reference in the Sample Viewer

The hosted Sample Viewer is at [github.khronos.org/glTF-Sample-Viewer-Release](https://github.khronos.org/glTF-Sample-Viewer-Release/). Its defaults are the ones Weeks 2 and 3 matched: Cannon Exterior, rotation +Z (90 degrees), Khronos PBR Neutral, exposure 0, environment intensity 1 and a blurred background.

1. **Open a private window** (Incognito in Chrome, InPrivate in Edge). The Sample Viewer remembers the last environment, camera and settings from earlier visits; a private window starts from the defaults.
2. Open this address, which loads the model and hides the UI:

```
https://github.khronos.org/glTF-Sample-Viewer-Release/?model=https://raw.githubusercontent.com/KhronosGroup/glTF-Sample-Assets/main/Models/DamagedHelmet/glTF-Binary/DamagedHelmet.glb&noUI
```

3. Make the page exactly 1280 x 720: press F12 for DevTools, then Ctrl+Shift+M for the device toolbar. Choose **Responsive** and type 1280 and 720. In the toolbar's ⋮ menu choose **Add device pixel ratio**, then set DPR to **1**; otherwise a laptop with display scaling captures at 1.25 or 1.5 times the size.
4. **Reload the page** (F5) so the viewer frames the model for this canvas size.
5. Wait until the loading ring in the middle has gone and the image has stopped changing.
6. In the device toolbar's ⋮ menu choose **Capture screenshot** (not "full size"). Chrome saves a PNG in your Downloads folder; move it to `captures/reference/DamagedHelmet.png` and check it is 1280 x 720.

If you open the UI later, note that the Sample Viewer's exposure slider runs backwards: its value v multiplies the image by 1 / 2^v.

### 2. Capture yours

```
viewer --size 1280x720 --screenshot captures/ours/DamagedHelmet.png
```

The defaults already match: front view, Sample Viewer framing, Cannon Exterior at 90 degrees, Khronos PBR Neutral, exposure 0, background blur 0.6.

### 3. Add `tools/compare_images.py`

The script needs Pillow and NumPy. It prints how far apart the images are and writes three files: a heatmap of the per-pixel difference, a strip with both images and the heatmap side by side, and a GIF that flicks between the two, which is the fastest way for your eye to find what changed.

```python
"""Compare two renders of the same view, pixel by pixel.

usage: python tools/compare_images.py ours.png reference.png [--out DIR] [--scale 4] [--crop X,Y,W,H]

Prints how far apart the images are and writes into DIR (default: compare/):
  heatmap.png  the per-pixel difference, amplified by --scale (black = identical)
  strip.png    ours | reference | heatmap, side by side
  flicker.gif  the two images alternating, the quickest way to see what moved or changed colour
Needs Pillow and NumPy: pip install pillow numpy
"""
import argparse
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

# Black -> purple -> orange -> pale yellow, so small and large differences are both easy to tell apart.
HEAT_STOPS = np.array([[0, 0, 0], [80, 18, 123], [221, 81, 58], [252, 253, 191]], dtype=np.float32)


def heat(values):
    """Maps 0..255 to the colour ramp above."""
    t = np.clip(values / 255.0, 0.0, 1.0) * (len(HEAT_STOPS) - 1)
    low = np.floor(t).astype(int).clip(0, len(HEAT_STOPS) - 2)
    frac = (t - low)[..., None]
    return (HEAT_STOPS[low] * (1 - frac) + HEAT_STOPS[low + 1] * frac).astype(np.uint8)


def labelled(image, text):
    image = image.copy()
    draw = ImageDraw.Draw(image)
    draw.rectangle([0, 0, 8 + 7 * len(text), 20], fill=(0, 0, 0))
    draw.text((4, 4), text, fill=(255, 255, 255))
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("ours")
    parser.add_argument("reference")
    parser.add_argument("--out", default="compare", help="folder for the output images")
    parser.add_argument("--scale", type=float, default=4.0, help="heatmap amplification")
    parser.add_argument("--crop", help="compare only this rectangle: X,Y,W,H in pixels from the top left")
    args = parser.parse_args()

    ours = Image.open(args.ours).convert("RGB")
    ref = Image.open(args.reference).convert("RGB")
    if ours.size != ref.size:
        sys.exit(f"The images differ in size: {ours.size} and {ref.size}. Render both at the same size.")
    if args.crop:
        x, y, w, h = (int(v) for v in args.crop.split(","))
        ours, ref = ours.crop((x, y, x + w, y + h)), ref.crop((x, y, x + w, y + h))

    a = np.asarray(ours, dtype=np.int16)
    b = np.asarray(ref, dtype=np.int16)
    diff = np.abs(a - b)
    per_pixel = diff.max(axis=2)   # the worst channel of each pixel
    mse = np.mean((a - b).astype(np.float64) ** 2)
    psnr = float("inf") if mse == 0 else 10 * math.log10(255.0**2 / mse)

    print(f"Compared {ours.size[0]} x {ours.size[1]} pixels")
    print(f"  mean difference      {diff.mean():6.2f} of 255   (R {diff[..., 0].mean():.2f}, "
          f"G {diff[..., 1].mean():.2f}, B {diff[..., 2].mean():.2f})")
    print(f"  mean signed (ours - reference)  R {np.mean(a[..., 0] - b[..., 0]):+.2f}, "
          f"G {np.mean(a[..., 1] - b[..., 1]):+.2f}, B {np.mean(a[..., 2] - b[..., 2]):+.2f}")
    print(f"  largest difference   {per_pixel.max()} of 255")
    for threshold in (4, 16, 32):
        print(f"  pixels off by > {threshold:2d}   {100.0 * np.mean(per_pixel > threshold):6.2f} %")
    print(f"  PSNR                 {psnr:6.2f} dB   (higher is closer; above 40 is hard to see)")

    os.makedirs(args.out, exist_ok=True)
    heatmap = Image.fromarray(heat(per_pixel.astype(np.float32) * args.scale))
    heatmap.save(os.path.join(args.out, "heatmap.png"))

    w, h = ours.size
    strip = Image.new("RGB", (3 * w, h))
    strip.paste(labelled(ours, "ours"), (0, 0))
    strip.paste(labelled(ref, "reference"), (w, 0))
    strip.paste(labelled(heatmap, f"difference x{args.scale:g}"), (2 * w, 0))
    strip.save(os.path.join(args.out, "strip.png"))

    frames = [labelled(ours, "ours"), labelled(ref, "reference")]
    frames[0].save(os.path.join(args.out, "flicker.gif"), save_all=True, append_images=frames[1:],
                   duration=700, loop=0)
    print(f"Wrote heatmap.png, strip.png and flicker.gif to {os.path.abspath(args.out)}")


if __name__ == "__main__":
    main()
```

**PSNR** (peak signal-to-noise ratio) is `10 log10(255^2 / mean squared error)`, in decibels. It is the standard first number for "how close are two images": above about 40 dB the difference is hard to see side by side, 30 to 40 dB is visible when you flick between them, and below 30 dB something is genuinely different. It treats every pixel equally and knows nothing about how eyes work; Phase 4 adds NVIDIA's FLIP, a perceptual metric, for the path-tracer comparison.

### 4. Compare

```
python tools/compare_images.py captures/ours/DamagedHelmet.png captures/reference/DamagedHelmet.png --out captures/compare/DamagedHelmet
```

The test run printed:

```
Compared 1280 x 720 pixels
  mean difference        1.51 of 255   (R 1.45, G 1.49, B 1.60)
  mean signed (ours - reference)  R +0.22, G +0.28, B +0.17
  largest difference   110 of 255
  pixels off by >  4     4.93 %
  pixels off by > 16     0.02 %
  pixels off by > 32     0.01 %
  PSNR                  41.63 dB   (higher is closer; above 40 is hard to see)
```

Most of the frame is background, which flatters the number. Crop to the helmet for the honest one: `--crop 440,160,400,450` gave a mean difference of 2.64 and 36.6 dB. Your numbers will be a little different: a different GPU, driver and browser each round slightly differently. Above about 35 dB for the whole frame, with no bright shapes in the heatmap, means the two viewers agree.

![The test run's helmet crop: ours, the Sample Viewer, and the difference amplified eight times](images/image-87cc5c1afd8e1814.png)

The test run’s helmet crop with `--scale 8`: yours on the left, the Sample Viewer in the middle, the difference on the right. An even purple haze and a few bright edge pixels, with no recognisable shape, is what a match looks like.

### 5. Read the heatmap

Open `strip.png` and `flicker.gif`. Three kinds of difference are expected, and none of them is a bug:

- **A faint, even purple over the model.** Tiny per-pixel differences, one or two levels: the BRDF lookup table is 256 pixels wide here and 1024 in the Sample Viewer, the GPUs filter textures slightly differently, and so on. A shift of a level or two in the signed mean is the same thing.
- **Bright pixels along edges.** Neither viewer anti-aliases, so a silhouette edge lands on slightly different pixels when the two rasterisers round differently. These make up the "largest difference" of about 100.
- **Faint stripes in the background.** The blurred sky is a smooth gradient, and two 8-bit roundings of the same gradient disagree by one level in stripes.

What would be a bug: a shape you can recognise in the heatmap (a reflection in the wrong place, one material brighter than the rest), or a signed mean of more than about 3 levels in one direction. The light views from Session 1 then tell you which term to look at: a wrong reflection lives in `--view specular`, a wrong tint in `--view diffuse`.

### 6. Prove the camera parameters line up

Capture one view that is not the default in both viewers. In the Sample Viewer add `&yaw=30&pitch=15&distance=-5` to the address (and reload); in yours:

```
viewer --size 1280x720 --yaw 30 --pitch 15 --distance -5 --screenshot captures/ours/DamagedHelmet_yaw30.png
```

The test run gave 40.3 dB: the helmet turned and moved closer identically. Then do MetalRoughSpheres both ways (in the Sample Viewer, replace `DamagedHelmet` with `MetalRoughSpheres` in the address, twice); the test run gave 42.9 dB.

Commit `tools/compare_images.py` and the `.gitignore` change.

**Checkpoint:** DamagedHelmet compares at about 35 dB or better for the whole frame, the heatmap shows only the three expected kinds of difference, and the yaw/pitch/distance view matches too.

## Session 4: Khronos test models and glTF alpha modes (about 2 hours)

Two models agreeing is a good sign, not proof. Khronos publishes test models that each isolate one feature a glTF renderer can get wrong. This session runs four of them through the same comparison, finds the one that fails, and fixes it.

### 1. The test models

| Model | What it checks | What correct looks like |
| --- | --- | --- |
| OrientationTest | Node rotations and the axis convention | Every arrow points the way its label says |
| TextureCoordinateTest | Where UV (0, 0) is | “Top Left” is in the top left, and so on |
| NormalTangentMirrorTest | Tangent space with mirrored UVs | The bumps look raised on both halves of each tile, never dented on one |
| AlphaBlendModeTest | `alphaMode` (opaque, mask, blend) and `alphaCutoff` | Every label under the panels shows a green tick |

Add them to `cmake/Assets.cmake`, after MetalRoughSpheres:

```cmake
# Khronos test models: each checks one part of a glTF renderer (CC0 or CC BY 4.0, see each model's README).
download_asset(${MODELS}/OrientationTest.glb ${GLTF_SAMPLE_ASSETS}/OrientationTest/glTF-Binary/OrientationTest.glb
    a91cf448f37de06ab61bc615e123692dd29ac185e6c69e1fdbf1cf53e41045b2)
download_asset(${MODELS}/TextureCoordinateTest.glb ${GLTF_SAMPLE_ASSETS}/TextureCoordinateTest/glTF-Binary/TextureCoordinateTest.glb
    fe75a63a0423c9a682bf46c3045b6328ae9c55abefc9a50adf3ec1d6dc6ea3b9)
download_asset(${MODELS}/NormalTangentMirrorTest.glb ${GLTF_SAMPLE_ASSETS}/NormalTangentMirrorTest/glTF-Binary/NormalTangentMirrorTest.glb
    31ce5f3c873fc55531a17ccacf001e3d1d482a508695aa826fa79cc196e0ce78)
download_asset(${MODELS}/AlphaBlendModeTest.glb ${GLTF_SAMPLE_ASSETS}/AlphaBlendModeTest/glTF-Binary/AlphaBlendModeTest.glb
    37c3577d143071b42dd46e9d942b157837eb25c6340112171d7faecaa987b14e)
```

Configure again to download them (about 4.5 MB).

### 2. Run the comparison on each

Capture yours with one command per model, for example in PowerShell:

```powershell
foreach ($m in "OrientationTest", "TextureCoordinateTest", "NormalTangentMirrorTest", "AlphaBlendModeTest") {
    .\build\release\viewer.exe assets\models\$m.glb --size 1280x720 --screenshot captures\ours\$m.png
}
```

or in bash on Arch:

```bash
for m in OrientationTest TextureCoordinateTest NormalTangentMirrorTest AlphaBlendModeTest; do
    ./build/release/viewer assets/models/$m.glb --size 1280x720 --screenshot captures/ours/$m.png
done
```

For each reference, use the same Sample Viewer address as in Session 3 with the model’s name in both places, for example `.../Models/OrientationTest/glTF-Binary/OrientationTest.glb`. Then run `compare_images.py` on each pair. The test run gave:

| Model | Mean difference | PSNR |
| --- | --- | --- |
| DamagedHelmet | 1.51 | 41.6 dB |
| MetalRoughSpheres | 1.37 | 42.9 dB |
| OrientationTest | 1.52 | 42.8 dB |
| TextureCoordinateTest | 1.92 | 39.6 dB |
| NormalTangentMirrorTest | 1.39 | 42.1 dB |
| AlphaBlendModeTest | 4.29 | **22.4 dB** |

Five pass. Week 2’s transforms, UV handling and MikkTSpace tangents hold up, which is worth a line in the devlog. AlphaBlendModeTest fails, and the model says so itself: in your render every panel is solid and the “Blend” label shows a red cross. The viewer ignores `alphaMode` entirely.

### 3. How glTF alpha works

glTF gives every material an `alphaMode`:

- **OPAQUE** (the default): alpha is ignored; the surface is solid.
- **MASK**: a cut-out. Pixels with alpha below `alphaCutoff` (default 0.5) are not drawn at all; the rest are solid. Leaves, fences and decals use it. In the shader this is one `discard`.
- **BLEND**: see-through. The surface’s colour is mixed with whatever is behind it, in proportion to alpha. That only works if what is behind has already been drawn, so blended parts are drawn last, furthest first, with the depth test on but depth writes off, so they do not hide each other.

Sorting whole parts by their centres is the standard real-time compromise. Two blended parts that cross each other can still come out in the wrong order; the exact fixes (order-independent transparency) are well beyond this project’s needs.

### 4. Implement it

In `src/Model.h`, an alpha mode type above `Material`, two fields in `Material`, and a centre on each primitive for sorting:

```cpp
// How a material's base colour alpha is used (glTF alphaMode)
enum class AlphaMode { Opaque, Mask, Blend };
```

```cpp
    bool doubleSided = false;
    AlphaMode alphaMode = AlphaMode::Opaque;
    float alphaCutoff = 0.5f;   // Mask: pixels with less alpha than this are not drawn
```

```cpp
    int material = -1;   // index into Model::materials, -1 = the glTF default material
    glm::vec3 center{0.0f};   // centre of its bounding box, in the mesh's own space: sorts blended draws
};
```

In `src/Model.cpp`:

1. In `loadPrimitive`, track the vertices’ box while reading them:

```cpp
    std::vector<Vertex> vertices(pos->count);
    glm::vec3 lo(std::numeric_limits<float>::max()), hi(std::numeric_limits<float>::lowest());
    for (cgltf_size v = 0; v < pos->count; ++v) {
        cgltf_accessor_read_float(pos, v, glm::value_ptr(vertices[v].position), 3);
        lo = glm::min(lo, vertices[v].position);
        hi = glm::max(hi, vertices[v].position);
```

2. At its end, next to `out.indexCount = ...`: `out.center = 0.5f * (lo + hi);`.
3. In `loadMaterial`, after `mat.doubleSided = m.double_sided;`:

```cpp
    if (m.alpha_mode == cgltf_alpha_mode_mask) mat.alphaMode = AlphaMode::Mask;
    else if (m.alpha_mode == cgltf_alpha_mode_blend) mat.alphaMode = AlphaMode::Blend;
    mat.alphaCutoff = m.alpha_cutoff;   // cgltf fills in the glTF default, 0.5
```

In `assets/shaders/pbr.frag`:

1. Two uniforms after `uFurnaceTest`:

```glsl
layout(location = 19) uniform int uAlphaMode;        // 0 opaque, 1 mask, 2 blend: the glTF alphaMode
layout(location = 20) uniform float uAlphaCutoff;
```

2. Constants below the view constants: `const int ALPHA_OPAQUE = 0, ALPHA_MASK = 1, ALPHA_BLEND = 2;`
3. In `main`, just before `vec3 n = shadingNormal();`. The test uses the material’s own alpha, so cut-outs stay cut out in the furnace test too:

```glsl
    if (uAlphaMode == ALPHA_MASK && baseColor.a < uAlphaCutoff) discard;   // cut-outs: leaves, fences, labels
    float alpha = uAlphaMode == ALPHA_BLEND ? baseColor.a : 1.0;           // opaque and mask ignore alpha
```

4. The last line writes that alpha: `fragColor = vec4(color, alpha);   // linear light; the tone-map pass turns it into display values`.

In `src/main.cpp`, the draw loop becomes two passes around the background. Replace the whole `for (const Draw& draw : model.draws) { ... }` loop with a lambda that draws one part, and a first pass that holds blended parts back:

```cpp
        auto materialOf = [&](const Draw& draw) -> const Material& {
            const int index = model.primitives[draw.primitive].material;
            return index >= 0 ? model.materials[index] : model.defaultMaterial;
        };
        auto drawPart = [&](const Draw& draw) {
            const Primitive& prim = model.primitives[draw.primitive];
            const Material& mat = materialOf(draw);
            const glm::mat4 world = draw.world;
            const glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(world)));

            glProgramUniformMatrix4fv(pbrProgram, 1, 1, GL_FALSE, glm::value_ptr(world));
            glProgramUniformMatrix3fv(pbrProgram, 2, 1, GL_FALSE, glm::value_ptr(normalMatrix));
            glProgramUniform4fv(pbrProgram, 3, 1, glm::value_ptr(mat.baseColorFactor));
            glProgramUniform1f(pbrProgram, 4, mat.metallicFactor);
            glProgramUniform1f(pbrProgram, 5, mat.roughnessFactor);
            glProgramUniform3fv(pbrProgram, 6, 1, glm::value_ptr(mat.emissiveFactor));
            glProgramUniform1f(pbrProgram, 7, mat.normalScale);
            glProgramUniform1f(pbrProgram, 8, mat.occlusionStrength);
            glProgramUniform1i(pbrProgram, 19, static_cast<int>(mat.alphaMode));
            glProgramUniform1f(pbrProgram, 20, mat.alphaCutoff);

            const GLuint textures[5] = {mat.baseColorTex, mat.metallicRoughnessTex, mat.normalTex, mat.occlusionTex,
                                        mat.emissiveTex};
            glBindTextures(0, 5, textures);   // units 0 to 4, matching the binding = N in pbr.frag

            if (mat.doubleSided) glDisable(GL_CULL_FACE);
            else glEnable(GL_CULL_FACE);
            glBindVertexArray(prim.vao);
            glDrawElements(GL_TRIANGLES, prim.indexCount, GL_UNSIGNED_INT, nullptr);
        };

        // Opaque and cut-out (mask) parts first, in any order: the depth test sorts them out.
        // Blended parts wait, with their distance from the camera, until everything behind them is drawn.
        std::vector<std::pair<float, const Draw*>> blended;
        for (const Draw& draw : model.draws) {
            if (materialOf(draw).alphaMode == AlphaMode::Blend) {
                const glm::vec4 center =
                    camera.view() * draw.world * glm::vec4(model.primitives[draw.primitive].center, 1.0f);
                blended.emplace_back(-center.z, &draw);   // the camera looks down -z
            } else {
                drawPart(draw);
            }
        }
```

Then, after the background block and before the scene’s `glPopDebugGroup();`, the second pass. The background pass switched programs, so the PBR program is bound again first:

```cpp
        // Blended (see-through) parts last, furthest first, so each one blends over what is behind it.
        // They are depth tested but do not write depth, so parts behind them stay visible. Sorting whole
        // parts by their centres is approximate: parts that cross each other can still come out in the wrong
        // order, which is the usual limit of sorted blending.
        if (!blended.empty()) {
            std::sort(blended.begin(), blended.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
            glUseProgram(pbrProgram);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            for (const auto& entry : blended) drawPart(*entry.second);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
```

The blended parts write into the HDR target, so the blend happens in linear light, before tone mapping, as in the Sample Viewer.

### 5. Re-test

Capture AlphaBlendModeTest again and compare. The test run went from 22.4 dB to **43.3 dB**, with a green tick under every panel. Re-run the other five as well: they should not move, and in the test run none did by more than rounding.

Keep the table in the devlog with the before and after for AlphaBlendModeTest; it is exactly the kind of evidence an interviewer asks about.

Commit: `git commit -am "glTF alpha modes; Khronos test models"`.

**Checkpoint:** all six models compare at about 35 dB or better, and AlphaBlendModeTest shows a green tick under every panel.

## Session 5: turntable, post and Phase 1 wrap-up (about 1.5 hours)

The roadmap’s Phase 1 post is a 10-second turntable of the lit model. Screen-recording the window would capture dropped frames and the UI; the screenshot machinery from Session 2 can save every frame exactly instead.

### 1. Turn the model, not the camera

A product turntable turns the object while the studio stays put, so reflections slide across the surface as it turns. That is the effect that shows off image-based lighting. Turning the camera instead would swing the background round with it. The model turns about the vertical axis through its centre, and the turntable saves frames exactly 360 / N degrees apart, so the last frame flows into the first and the video loops without a jump.

In `src/Options.h`, below `screenshotPath`:

```cpp
    int turntableFrames = 0;       // above 0: save this many frames of one full turn, then quit
    std::string turntableDir = "turntable";
```

In `src/Options.cpp`:

1. Two more lines at the end of the usage text (the `--screenshot` line loses its closing `);`):

```cpp
        "  --screenshot FILE     render one frame, save it as a PNG and quit\n"
        "  --turntable N         save N frames of one full turn of the model and quit\n"
        "  --turntable-dir DIR   where the turntable frames go (default: turntable)\n");
```

2. Above `bool ok = true;` add `float number = 0.0f;`.
3. Two branches after the `--screenshot` one:

```cpp
        } else if (std::strcmp(arg, "--turntable") == 0) {
            ok = toFloat(value, number) && number >= 1.0f;
            options.turntableFrames = static_cast<int>(number);
        } else if (std::strcmp(arg, "--turntable-dir") == 0) {
            options.turntableDir = value;
```

In `src/main.cpp`:

1. Add `#include <glm/gtc/constants.hpp>` above `<glm/gtc/type_ptr.hpp>`.
2. Above `main`:

```cpp
// Turns the model about the vertical axis through its centre: for the turntable.
static glm::mat4 spinMatrix(const Model& model, float angle)
{
    const glm::vec3 center = 0.5f * (model.boundsMin + model.boundsMax);
    return glm::translate(glm::mat4(1.0f), center) * glm::rotate(glm::mat4(1.0f), angle, glm::vec3(0, 1, 0)) *
           glm::translate(glm::mat4(1.0f), -center);
}
```

3. A turntable is a capture too: `const bool capturing = !options.screenshotPath.empty() || options.turntableFrames > 0;`
4. Below `bool vsync = !capturing;`, the spin state, and the clock below `screenshotRequested`:

```cpp
    bool spin = false;
    float spinDegreesPerSecond = 30.0f;
    float spinAngle = 0.0f;
    int capturedFrames = 0;
    bool screenshotRequested = false;
    double lastTime = glfwGetTime();
```

5. In the loop, after the dropped-file block. During a turntable the angle comes from the frame number, never from the clock, so every frame lands exactly where it should however long it took to render:

```cpp
        const double now = glfwGetTime();
        const float dt = float(now - lastTime);
        lastTime = now;
        if (options.turntableFrames > 0) {
            spinAngle = glm::two_pi<float>() * float(capturedFrames) / float(options.turntableFrames);
        } else if (spin) {
            spinAngle = std::fmod(spinAngle + glm::radians(spinDegreesPerSecond) * dt, glm::two_pi<float>());
        }
```

6. Beside Reset view:

```cpp
        ImGui::SameLine();
        ImGui::Checkbox("Spin model", &spin);
        ImGui::SliderFloat("Spin speed", &spinDegreesPerSecond, -90.0f, 90.0f, "%.0f deg/s");
```

7. Apply the spin in the draw code from Session 4. Above `auto materialOf`, add `const glm::mat4 spinTransform = spinMatrix(model, spinAngle);`. In `drawPart`, `const glm::mat4 world = spinTransform * draw.world;`. In the sorting pass, the centre turns too:

```cpp
                const glm::vec4 center = camera.view() * spinTransform * draw.world *
                                         glm::vec4(model.primitives[draw.primitive].center, 1.0f);
```

8. In the captures block, between the `--screenshot` capture and the F12 one:

```cpp
        if (options.turntableFrames > 0) {
            char name[32];
            std::snprintf(name, sizeof(name), "/frame_%04d.png", capturedFrames);
            saveScreenshot(display.color, width, height, options.turntableDir + name);
            if (++capturedFrames == options.turntableFrames) glfwSetWindowShouldClose(window, GLFW_TRUE);
        }
```

Add `turntable/` to `.gitignore`. Build, tick Spin model and watch the reflections move over the helmet.

### 2. Render the frames

```
viewer --size 3840x2160 --pitch 10 --distance -3 --turntable 300
```

Three hundred frames is ten seconds at 30 frames per second. `--pitch 10` looks slightly down, which reads better than eye level, and `--distance -3` moves in a little from the Sample Viewer’s wide margin. Try other values with `--screenshot` first, and check the side view too (`--yaw 90`): the turning model must stay inside the frame at every angle.

Why 4K for a 1080p video: neither viewer anti-aliases, so edges shimmer as the model turns. Rendering at twice the width and height and shrinking the result averages four samples into every output pixel, which is 4x supersampling with no code at all. It costs disk space: the test run’s 300 frames took 800 MB, so delete the folder once the video is made.

### 3. Encode the video

```
ffmpeg -framerate 30 -i turntable/frame_%04d.png -vf "scale=1920:1080:flags=lanczos,format=yuv420p" -c:v libx264 -preset slow -crf 18 -movflags +faststart docs/media/turntable.mp4
```

- `scale=1920:1080:flags=lanczos` does the supersampling shrink with a sharp filter.
- `format=yuv420p` is the pixel format every phone and LinkedIn’s player can decode; without it some players show a black video.
- `-crf 18` is visually lossless for H.264; `-preset slow` spends encoding time for a smaller file.
- `-movflags +faststart` puts the index at the front so the video starts playing before it has fully downloaded.

For the README, a smaller GIF from the video (about 5 MB in the test run):

```
ffmpeg -i docs/media/turntable.mp4 -vf "fps=15,scale=640:-1:flags=lanczos,split[a][b];[a]palettegen[p];[b][p]paletteuse" docs/media/turntable.gif
```

The `palettegen`/`paletteuse` pair builds a 256-colour palette from the video itself; GIF’s default palette would band the smooth background badly.

### 4. Close Phase 1

1. **README.** Put the GIF at the top, then: one paragraph on what the viewer is, the feature list so far (glTF 2.0 metal/rough with normal and occlusion maps, image-based lighting with the split sum and multiple-scattering compensation, white furnace test, debug views for material inputs and lighting terms, repeatable command-line captures), build steps for Windows and Arch, and the comparison table from Session 4 with one sentence on how it was measured. End with the credits.
2. **Roadmap.** Tick Phase 1’s boxes in the roadmap doc. Leave the shadow map unticked, with a note that it moved to Phase 6.
3. **Tag the release.** `git tag -a v0.1 -m "Phase 1: glTF viewer with image-based lighting, matched to the Khronos Sample Viewer"`, then `git push --follow-tags`. A tag gives the post a permanent link to the code as it was.
4. **Devlog.** Create `docs/devlog/week-04.md` with the usual headings. Three things worth writing down, because they make good interview answers: how you found that the Sample Viewer frames a cube around each bounding sphere (its numbers did not match until you read its code), the AlphaBlendModeTest before and after, and what PSNR does and does not tell you. Save `strip.png` and `flicker.gif` from the DamagedHelmet comparison into `docs/media/`.

### 5. The Phase 1 post

The roadmap asks for the turntable with one line on what image-based lighting is. Two images work better than one on LinkedIn: the video first, then the comparison strip as proof. Something like:

> Phase 1 of my real-time OpenPBR renderer (C++, OpenGL 4.6) is done: glTF models lit by image-based lighting. Every direction of a 360-degree HDR photo becomes a light, precomputed into a few small maps so each pixel needs only a few texture lookups. To check it, I rendered the same model in my viewer and in Khronos’s official glTF Sample Viewer and compared them pixel by pixel: on average they differ by 1.5 levels out of 255. Next: the OpenPBR material model.

Rewrite it in your own words and use your own numbers. Credit lines:

- “DamagedHelmet by theblueturtle\_, glTF conversion by ctxwing, CC BY-NC 4.0.”
- “Cannon Exterior HDRI by Greg Zaal, Poly Haven, CC0.”

Push: `git push`.

**Checkpoint:** `turntable.mp4` plays as a seamless 10-second loop, the README shows the GIF and the comparison table, `v0.1` is tagged, and `week-04.md` is committed.

## Troubleshooting

Most problems this week are a comparison that is not comparing like with like: a different size, camera or setting on one side. Check those before suspecting the renderer.

| Symptom | Likely cause | Fix |
| --- | --- | --- |
| `compare_images.py` says the images differ in size | The Sample Viewer capture was taken at a device pixel ratio above 1, or not in the device toolbar | Set DPR to 1 in the device toolbar and capture again; check the PNG is 1280 x 720 |
| The heatmap shows the whole helmet as a bright outline, offset to one side | The cameras differ: the reference was framed for another canvas size, or the URL has leftover yaw, pitch or distance | Reload the Sample Viewer after setting the size; use the same three values in both |
| The whole reference is darker or brighter, or the background is sharp | Settings carried over from an earlier visit to the Sample Viewer | Capture in a private window |
| A green ring in the middle of the reference, or a hazy overlay | The capture was taken while it was still loading | Wait until the ring is gone and the image has settled |
| Your screenshot shows the UI, or is the wrong size | It was read from the window, not the display target | Save `display.color`, before `ImGui::Render()` |
| Screenshot upside down | Rows not flipped | Keep `stbi_flip_vertically_on_write(1)` |
| Screenshot slanted, or garbled from the second row on | Pack alignment left at 4 for an RGB image whose width is not a multiple of 4 | `glPixelStorei(GL_PACK_ALIGNMENT, 1)` before `glGetTextureImage` |
| Window black, but screenshots are fine | The present blit is missing or reads the wrong framebuffer | Blit from `display.fbo` to framebuffer 0 after the captures |
| UI missing or drawn into the screenshot | ImGui rendered before the present step, or with the display target still bound | Present first (which binds framebuffer 0), then `ImGui::Render()` |
| Linker error: undefined `stbi_write_png` | `STB_IMAGE_WRITE_IMPLEMENTATION` missing, or defined in two files | Define it once, in `Screenshot.cpp`, before the include |
| The model opens far away or cut off | `frame` called with `boundsMin`/`boundsMax` instead of the view bounds, or with the wrong aspect | Pass `viewBoundsMin`, `viewBoundsMax` and the render size’s aspect |
| `--yaw 30` turns the opposite way from `yaw=30` in the Sample Viewer | Sign of yaw not flipped | `yaw = -glm::radians(yawDegrees)` in `applySampleViewerOffsets` |
| AlphaBlendModeTest: blended panels hide what is behind them | Depth writes left on, or blended parts drawn before the background | `glDepthMask(GL_FALSE)` in the blend pass, which runs after the background |
| AlphaBlendModeTest: the cut-off panels show their full height | The `discard` uses the alpha after the furnace override, or `uAlphaMode` never uploaded | Test `baseColor.a` before the override; upload locations 19 and 20 in `drawPart` |
| ffmpeg: “No such file or directory” for `frame_%04d.png` | Run from another folder, or the frames went elsewhere | Run ffmpeg from the folder holding `turntable/`, or pass the full path |
| The video will not play on a phone, or plays black | Pixel format left at the default for RGB input | Keep `format=yuv420p` in the filter |

## References for this week

- [Khronos glTF Sample Viewer](https://github.khronos.org/glTF-Sample-Viewer-Release/), the reference you compare against; its source and URL parameters are documented in the [glTF-Sample-Viewer repository](https://github.com/KhronosGroup/glTF-Sample-Viewer).
- [glTF-Sample-Renderer](https://github.com/KhronosGroup/glTF-Sample-Renderer): `source/gltf/user_camera.js` (`resetView`, `fitDistanceToExtents`) and `source/gltf/gltf_utils.js` (`getExtentsFromAccessor`) are where its framing comes from.
- [glTF 2.0 specification, alpha coverage](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#alpha-coverage): the exact rules for `alphaMode` and `alphaCutoff`.
- [glTF-Sample-Assets](https://github.com/KhronosGroup/glTF-Sample-Assets): the test models, each with a README describing what correct looks like.
- LearnOpenGL: [Blending](https://learnopengl.com/Advanced-OpenGL/Blending), on why see-through objects are drawn last and sorted.
- [stb\_image\_write](https://github.com/nothings/stb/blob/master/stb_image_write.h): the PNG writer, documented in its header.
- [FFmpeg H.264 encoding guide](https://trac.ffmpeg.org/wiki/Encode/H.264): what `-crf` and `-preset` trade off.
- [NVIDIA FLIP](https://github.com/NVlabs/flip): the perceptual image metric the roadmap uses in Phase 4, for when PSNR is not enough.
