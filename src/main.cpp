#include <glad/gl.h>
#define GLFW_INCLUDE_NONE   // glad provides the OpenGL declarations, not GLFW
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "Camera.h"
#include "Environment.h"
#include "MaterialEditor.h"
#include "Model.h"
#include "Options.h"
#include "RenderTarget.h"
#include "Screenshot.h"
#include "Shader.h"

// Laptops with two GPUs: ask the driver for the discrete one (Windows only).
#ifdef _WIN32
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

static void GLAPIENTRY onGlDebugMessage(GLenum, GLenum, GLuint id, GLenum severity, GLsizei,
                                        const GLchar* message, const void*)
{
    const char* level = severity == GL_DEBUG_SEVERITY_HIGH     ? "HIGH"
                        : severity == GL_DEBUG_SEVERITY_MEDIUM ? "MEDIUM"
                        : severity == GL_DEBUG_SEVERITY_LOW    ? "LOW"
                                                               : "INFO";
    std::fprintf(stderr, "[GL %s] (id %u) %s\n", level, id, message);
    if (severity == GL_DEBUG_SEVERITY_HIGH) {
        std::fflush(stderr);   // put a breakpoint here; the call stack shows the GL call that failed
    }
}

static void enableGlDebugOutput()
{
    GLint flags = 0;
    glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
    if (!(flags & GL_CONTEXT_FLAG_DEBUG_BIT)) {
        std::fprintf(stderr, "Warning: no debug context, GL errors will be silent\n");
        return;
    }
    glEnable(GL_DEBUG_OUTPUT);
    glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
    glDebugMessageCallback(onGlDebugMessage, nullptr);
    glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
}

static std::string g_droppedFile;   // set when a file is dragged onto the window

// Light settings shown in the UI. Positions scale with the model so any glTF gets sensible defaults.
struct Lights {
    bool enabled = false;   // off by default: the environment lights the scene, as in the Khronos Sample Viewer
    float sunAzimuth = glm::radians(45.0f);
    float sunElevation = glm::radians(50.0f);
    glm::vec3 sunColor{1.0f};
    float sunIntensity = 3.0f;
    glm::vec3 pointPosition{2.0f, 1.5f, 2.0f};
    glm::vec3 pointColor{1.0f, 0.85f, 0.7f};
    float pointIntensity = 10.0f;
};

struct EnvironmentSettings {
    float rotationDegrees = 90.0f;   // 90 puts the panorama's centre at +Z, matching the Khronos Sample Viewer
    float intensity = 1.0f;
    bool showBackground = true;
    float backgroundBlur = 0.6f;   // the Khronos Sample Viewer blurs its background by default too
    bool furnaceTest = false;
};

static bool endsWith(const std::string& text, const std::string& suffix)
{
    return text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

// Loads a model and, only if that worked, replaces the current one and frames the camera on it.
static bool openModel(const std::string& path, Model& model, OrbitCamera& camera, Lights& lights, float aspect)
{
    Model loaded;
    if (!loadModel(path, loaded)) {
        destroyModel(loaded);   // frees anything created before the failure
        return false;
    }
    destroyModel(model);
    model = loaded;

    const glm::vec3 center = 0.5f * (model.boundsMin + model.boundsMax);
    const float radius = 0.5f * glm::length(model.boundsMax - model.boundsMin);
    camera.frame(model.viewBoundsMin, model.viewBoundsMax, aspect);
    lights.pointPosition = center + radius * glm::vec3(1.2f, 1.0f, 1.2f);
    lights.pointIntensity = 3.0f * glm::dot(lights.pointPosition - center, lights.pointPosition - center);
    return true;
}

// Turns the model about the vertical axis through its centre: for the turntable.
static glm::mat4 spinMatrix(const Model& model, float angle)
{
    const glm::vec3 center = 0.5f * (model.boundsMin + model.boundsMax);
    return glm::translate(glm::mat4(1.0f), center) * glm::rotate(glm::mat4(1.0f), angle, glm::vec3(0, 1, 0)) *
           glm::translate(glm::mat4(1.0f), -center);
}

int main(int argc, char** argv)
{
    Options options;
    if (!parseOptions(argc, argv, options)) return EXIT_FAILURE;
    const bool capturing = !options.screenshotPath.empty() || options.turntableFrames > 0;

    glfwSetErrorCallback([](int code, const char* text) { std::fprintf(stderr, "[GLFW %d] %s\n", code, text); });
    if (!glfwInit()) return EXIT_FAILURE;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_CONTEXT_DEBUG, GLFW_TRUE);

    // The window starts at the render size, shrunk to fit the screen if it is too big. A render size larger
    // than the screen still renders at full size and is shown scaled down.
    int areaX = 0, areaY = 0, areaW = 0, areaH = 0;
    glfwGetMonitorWorkarea(glfwGetPrimaryMonitor(), &areaX, &areaY, &areaW, &areaH);
    float fit = 1.0f;
    if (areaW > 0 && areaH > 0)
        fit = std::min({1.0f, 0.9f * float(areaW) / float(options.width), 0.9f * float(areaH) / float(options.height)});
    GLFWwindow* window = glfwCreateWindow(int(float(options.width) * fit), int(float(options.height) * fit),
                                          "OpenPBR Viewer", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return EXIT_FAILURE;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(capturing ? 0 : 1);   // captures run as fast as they can
    glfwSetDropCallback(window, [](GLFWwindow*, int count, const char** paths) {
        if (count > 0) g_droppedFile = paths[0];
    });

    if (!gladLoadGL(glfwGetProcAddress)) {
        std::fprintf(stderr, "gladLoadGL failed\n");
        return EXIT_FAILURE;
    }
    std::printf("OpenGL %s\nRenderer: %s\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
                reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    enableGlDebugOutput();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    const float uiScale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());
    ImGui::GetStyle().ScaleAllSizes(uiScale);
    ImGui::GetStyle().FontScaleDpi = uiScale;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 460");

    LiveProgram livePbr, liveToneMap, liveBackground;
    livePbr.vertPath = ASSET_DIR "shaders/pbr.vert";
    livePbr.fragPath = ASSET_DIR "shaders/pbr.frag";
    liveToneMap.vertPath = ASSET_DIR "shaders/fullscreen.vert";
    liveToneMap.fragPath = ASSET_DIR "shaders/tonemap.frag";
    liveBackground.vertPath = ASSET_DIR "shaders/background.vert";
    liveBackground.fragPath = ASSET_DIR "shaders/background.frag";
    LiveProgram* const livePrograms[] = {&livePbr, &liveToneMap, &liveBackground};
    for (LiveProgram* program : livePrograms)
        if (!buildProgram(*program)) return EXIT_FAILURE;

    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);   // filter across cube face edges instead of showing seams

    IblPrograms iblPrograms;
    if (!loadIblPrograms(iblPrograms)) return EXIT_FAILURE;
    const GLuint brdfLut = createBrdfLut(iblPrograms);
    Environment environment;
    const std::string startEnvironment =
        options.environmentPath.empty() ? ASSET_DIR "environments/Cannon_Exterior.hdr" : options.environmentPath;
    if (!loadEnvironment(startEnvironment, iblPrograms, environment)) return EXIT_FAILURE;
    Environment furnace = createUniformEnvironment(glm::vec3(1.0f), iblPrograms);
    EnvironmentSettings envSettings;
    envSettings.backgroundBlur = options.backgroundBlur;
    envSettings.showBackground = options.showBackground;

    GLuint emptyVao = 0;   // core profile needs a VAO bound for every draw, even one with no vertex inputs
    glCreateVertexArrays(1, &emptyVao);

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
    for (const std::string& setting : options.materialSettings) {
        for (Material& material : model.materials)
            if (!setParameter(material.openPbr, setting)) return EXIT_FAILURE;
    }
    GLuint materialBuffer = 0;   // every material's parameters, read by pbr.frag
    glCreateBuffers(1, &materialBuffer);
    glObjectLabel(GL_BUFFER, materialBuffer, -1, "Materials");
    int selectedMaterial = 0;
    camera.applySampleViewerOffsets(options.yawDegrees, options.pitchDegrees, options.distance);

    RenderTarget hdr, display;
    const int maxSamples = maxHdrSamples();
    int samples = std::min(options.samples, maxSamples);
    int debugView = options.view;
    int toneMapper = options.toneMapper;
    float exposureEV = options.exposureEV;
    bool vsync = !capturing;
    bool spin = false;
    float spinDegreesPerSecond = 30.0f;
    float spinAngle = 0.0f;
    int capturedFrames = 0;
    bool screenshotRequested = false;
    double lastTime = glfwGetTime();
    double nextShaderCheck = 0.0;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        int windowW = 0, windowH = 0;
        glfwGetFramebufferSize(window, &windowW, &windowH);
        if (windowW == 0 || windowH == 0) {
            glfwWaitEvents();
            continue;
        }
        renderSize(width, height);
        const float aspect = float(width) / float(height);
        if (!g_droppedFile.empty()) {
            if (endsWith(g_droppedFile, ".hdr")) loadEnvironment(g_droppedFile, iblPrograms, environment);
            else openModel(g_droppedFile, model, camera, lights, aspect);
            g_droppedFile.clear();
        }

        const double now = glfwGetTime();
        const float dt = float(now - lastTime);
        lastTime = now;
        if (now >= nextShaderCheck) {   // four times a second is quick enough to feel instant
            for (LiveProgram* program : livePrograms) rebuildIfChanged(*program);
            nextShaderCheck = now + 0.25;
        }
        const GLuint pbrProgram = livePbr.id, toneMapProgram = liveToneMap.id, backgroundProgram = liveBackground.id;
        if (options.turntableFrames > 0) {
            spinAngle = glm::two_pi<float>() * float(capturedFrames) / float(options.turntableFrames);
        } else if (spin) {
            spinAngle = std::fmod(spinAngle + glm::radians(spinDegreesPerSecond) * dt, glm::two_pi<float>());
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGuiIO& io = ImGui::GetIO();
        if (!io.WantCaptureMouse) {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                camera.yaw -= io.MouseDelta.x * 0.005f;
                camera.pitch += io.MouseDelta.y * 0.005f;
                camera.pitch = glm::clamp(camera.pitch, glm::radians(-89.0f), glm::radians(89.0f));
            }
            camera.radius = glm::clamp(camera.radius * std::pow(0.9f, io.MouseWheel), 0.05f * camera.sceneRadius,
                                       50.0f * camera.sceneRadius);
        }

        ImGui::Begin("Viewer");
        ImGui::Text("%.1f fps (%.2f ms)", io.Framerate, 1000.0f / io.Framerate);
        if (ImGui::Checkbox("VSync", &vsync)) glfwSwapInterval(vsync ? 1 : 0);
        for (const LiveProgram* program : livePrograms) {   // a reload failed: the previous shader keeps running
            if (program->error.empty()) continue;
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.45f, 0.4f, 1.0f));
            ImGui::TextWrapped("%s", program->error.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::TextDisabled("Drop a .glb, .gltf or .hdr file on the window to open it");
        if (ImGui::Button("DamagedHelmet"))
            openModel(ASSET_DIR "models/DamagedHelmet.glb", model, camera, lights, aspect);
        ImGui::SameLine();
        if (ImGui::Button("MetalRoughSpheres"))
            openModel(ASSET_DIR "models/MetalRoughSpheres.glb", model, camera, lights, aspect);
        ImGui::SameLine();
        if (ImGui::Button("Sphere")) openModel("sphere", model, camera, lights, aspect);
        ImGui::Combo("View", &debugView,
                     "Lit\0Base colour\0Metallic\0Roughness\0Normal\0Occlusion\0Emissive\0UV\0"
                     "Diffuse light (IBL)\0Specular light (IBL)\0Sun and point light\0");
        if (ImGui::Button("Save screenshot (F12)") || ImGui::IsKeyPressed(ImGuiKey_F12, false)) screenshotRequested = true;
        ImGui::SameLine();
        ImGui::TextDisabled("%d x %d", width, height);
        const char* const sampleNames[] = {"Off", "2 samples", "4 samples", "8 samples"};
        int sampleChoice = samples >= 8 ? 3 : samples >= 4 ? 2 : samples >= 2 ? 1 : 0;
        if (ImGui::Combo("Edge smoothing", &sampleChoice, sampleNames, 4)) samples = std::min(1 << sampleChoice, maxSamples);
        ImGui::SeparatorText("Camera");
        if (ImGui::Button("Reset view")) camera.frame(model.viewBoundsMin, model.viewBoundsMax, aspect);
        ImGui::SameLine();
        ImGui::Checkbox("Spin model", &spin);
        ImGui::SliderFloat("Spin speed", &spinDegreesPerSecond, -90.0f, 90.0f, "%.0f deg/s");
        ImGui::SliderFloat("Exposure (EV)", &exposureEV, -6.0f, 6.0f, "%.1f");
        ImGui::Combo("Tone mapper", &toneMapper, "Khronos PBR Neutral\0ACES (Narkowicz)\0None (clamp)\0");
        ImGui::SeparatorText("Environment");
        if (ImGui::Button("Cannon Exterior"))
            loadEnvironment(ASSET_DIR "environments/Cannon_Exterior.hdr", iblPrograms, environment);
        ImGui::SameLine();
        if (ImGui::Button("Studio Neutral")) loadEnvironment(ASSET_DIR "environments/neutral.hdr", iblPrograms, environment);
        ImGui::SliderFloat("Rotation", &envSettings.rotationDegrees, -180.0f, 180.0f, "%.0f deg");
        ImGui::SliderFloat("Intensity", &envSettings.intensity, 0.0f, 4.0f);
        ImGui::Checkbox("Background", &envSettings.showBackground);
        ImGui::SameLine();
        ImGui::SliderFloat("Blur", &envSettings.backgroundBlur, 0.0f, 1.0f);
        ImGui::Checkbox("White furnace test", &envSettings.furnaceTest);
        ImGui::SeparatorText("Lights");
        ImGui::Checkbox("Sun and point light", &lights.enabled);
        ImGui::SliderAngle("Sun azimuth", &lights.sunAzimuth, -180.0f, 180.0f);
        ImGui::SliderAngle("Sun elevation", &lights.sunElevation, -90.0f, 90.0f);
        ImGui::ColorEdit3("Sun colour", &lights.sunColor.x);
        ImGui::DragFloat("Sun intensity", &lights.sunIntensity, 0.05f, 0.0f, 100.0f);
        ImGui::DragFloat3("Point position", &lights.pointPosition.x, 0.05f);
        ImGui::ColorEdit3("Point colour", &lights.pointColor.x);
        ImGui::DragFloat("Point intensity", &lights.pointIntensity, 0.1f, 0.0f, 10000.0f);
        ImGui::End();
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 20.0f, 20.0f), ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
        drawMaterialEditor(model, selectedMaterial);

        // ---- Scene pass: draw the model into the HDR target in linear light ----
        resizeRenderTarget(hdr, width, height, samples, GL_RGBA16F, true, "HDR");
        glBindFramebuffer(GL_FRAMEBUFFER, hdr.fbo);
        glViewport(0, 0, width, height);
        const float clearColor[4] = {0.02f, 0.02f, 0.025f, 1.0f};
        const float clearDepth = 1.0f;
        glClearNamedFramebufferfv(hdr.fbo, GL_COLOR, 0, clearColor);
        glClearNamedFramebufferfv(hdr.fbo, GL_DEPTH, 0, &clearDepth);
        glEnable(GL_DEPTH_TEST);

        glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, -1, "Scene");
        glUseProgram(pbrProgram);
        const glm::mat4 viewProj = camera.projection(aspect) * camera.view();
        const glm::mat3 envRotation =
        glm::mat3(glm::rotate(glm::mat4(1.0f), glm::radians(envSettings.rotationDegrees), glm::vec3(0, 1, 0)));
        glProgramUniformMatrix4fv(pbrProgram, 0, 1, GL_FALSE, glm::value_ptr(viewProj));
        glProgramUniform1i(pbrProgram, 9, debugView);
        const glm::vec3 sunDir(std::cos(lights.sunElevation) * std::sin(lights.sunAzimuth), std::sin(lights.sunElevation),
                               std::cos(lights.sunElevation) * std::cos(lights.sunAzimuth));
        glProgramUniform3fv(pbrProgram, 10, 1, glm::value_ptr(camera.position()));
        glProgramUniform3fv(pbrProgram, 11, 1, glm::value_ptr(sunDir));
        const bool lightsOn = lights.enabled && !envSettings.furnaceTest;
        const float lightScale = lightsOn ? 1.0f : 0.0f;
        glProgramUniform3fv(pbrProgram, 12, 1, glm::value_ptr(lights.sunColor * lights.sunIntensity * lightScale));
        glProgramUniform3fv(pbrProgram, 13, 1, glm::value_ptr(lights.pointPosition));
        glProgramUniform3fv(pbrProgram, 14, 1, glm::value_ptr(lights.pointColor * lights.pointIntensity * lightScale));

        const Environment& env = envSettings.furnaceTest ? furnace : environment;
        const float envIntensity = envSettings.furnaceTest ? 1.0f : envSettings.intensity;
        glProgramUniform1f(pbrProgram, 15, envIntensity);
        glProgramUniformMatrix3fv(pbrProgram, 16, 1, GL_FALSE, glm::value_ptr(envRotation));
        glProgramUniform1i(pbrProgram, 17, env.prefilteredMips);
        glProgramUniform1i(pbrProgram, 18, envSettings.furnaceTest ? 1 : 0);
        glBindTextureUnit(5, env.irradiance);
        glBindTextureUnit(6, env.prefiltered);
        glBindTextureUnit(7, brdfLut);

        // Send every material each frame: it is a few kilobytes at most, and edits show up at once.
        // The glTF default material goes last, for the parts that name none.
        std::vector<GpuMaterial> gpuMaterials;
        for (const Material& material : model.materials) gpuMaterials.push_back(toGpu(material.openPbr));
        gpuMaterials.push_back(toGpu(model.defaultMaterial.openPbr));
        glNamedBufferData(materialBuffer, gpuMaterials.size() * sizeof(GpuMaterial), gpuMaterials.data(), GL_STREAM_DRAW);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, materialBuffer);
        const glm::mat4 spinTransform = spinMatrix(model, spinAngle);
        auto materialOf = [&](const Draw& draw) -> const Material& {
            const int index = model.primitives[draw.primitive].material;
            return index >= 0 ? model.materials[index] : model.defaultMaterial;
        };
        auto drawPart = [&](const Draw& draw) {
            const Primitive& prim = model.primitives[draw.primitive];
            const Material& mat = materialOf(draw);
            const glm::mat4 world = spinTransform * draw.world;
            const glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(world)));

            glProgramUniformMatrix4fv(pbrProgram, 1, 1, GL_FALSE, glm::value_ptr(world));
            glProgramUniformMatrix3fv(pbrProgram, 2, 1, GL_FALSE, glm::value_ptr(normalMatrix));
            glProgramUniform1i(pbrProgram, 3, prim.material >= 0 ? prim.material : int(model.materials.size()));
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
                const glm::vec4 center = camera.view() * spinTransform * draw.world *
                                         glm::vec4(model.primitives[draw.primitive].center, 1.0f);
                blended.emplace_back(-center.z, &draw);   // the camera looks down -z
            } else {
                drawPart(draw);
            }
        }

        // Background: drawn after the solid parts, on the far plane, so it only fills pixels they left empty.
        if (debugView == 0 && (envSettings.showBackground || envSettings.furnaceTest)) {
            const glm::mat4 viewRotation = glm::mat4(glm::mat3(camera.view()));   // no translation: the sky is infinitely far
            const glm::mat4 invViewRotProj = glm::inverse(camera.projection(aspect) * viewRotation);
            glUseProgram(backgroundProgram);
            glProgramUniformMatrix4fv(backgroundProgram, 0, 1, GL_FALSE, glm::value_ptr(invViewRotProj));
            glProgramUniformMatrix3fv(backgroundProgram, 1, 1, GL_FALSE, glm::value_ptr(envRotation));
            glProgramUniform1f(backgroundProgram, 2, envIntensity);
            glProgramUniform1f(backgroundProgram, 3, envSettings.furnaceTest ? 0.0f : envSettings.backgroundBlur);
            glProgramUniform1i(backgroundProgram, 4, env.prefilteredMips);
            const glm::vec3 backwards = glm::normalize(camera.position() - camera.target);
            const glm::vec3 boxOffset = options.matchKhronos ? 0.1f * backwards : glm::vec3(0.0f);
            glProgramUniform3fv(backgroundProgram, 5, 1, glm::value_ptr(boxOffset));
            glBindTextureUnit(0, env.cubemap);
            glBindTextureUnit(1, env.prefiltered);
            glDisable(GL_CULL_FACE);
            glDepthFunc(GL_LEQUAL);    // the far plane has depth 1.0, equal to the cleared depth
            glDepthMask(GL_FALSE);
            glBindVertexArray(emptyVao);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glDepthMask(GL_TRUE);
            glDepthFunc(GL_LESS);
        }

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
        glPopDebugGroup();

        // ---- Tone-map pass: HDR target -> display target (8-bit, ready to show or save) ----
        glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, -1, "Tone map");
        resizeRenderTarget(display, width, height, 1, GL_RGBA8, false, "Display");
        glBindFramebuffer(GL_FRAMEBUFFER, display.fbo);
        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glUseProgram(toneMapProgram);
        const bool lightView = debugView == 0 || debugView >= 8;    // light: exposure and tone mapping apply
        const bool colourView = debugView == 1 || debugView == 6;   // base colour and emissive are colours
        const int mode = lightView ? 0 : (colourView ? 1 : 2);
        glProgramUniform1f(toneMapProgram, 0, std::exp2(exposureEV));
        glProgramUniform1i(toneMapProgram, 1, toneMapper);
        glProgramUniform1i(toneMapProgram, 2, mode);
        glProgramUniform1i(toneMapProgram, 3, options.matchKhronos ? 1 : 0);
        glProgramUniform1i(toneMapProgram, 4, samples > 1 ? 1 : 0);
        glBindTextureUnit(samples > 1 ? 1 : 0, hdr.color);
        glBindVertexArray(emptyVao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glPopDebugGroup();

        // ---- Captures: read the display target, which holds exactly what is shown, without the UI ----
        if (!options.screenshotPath.empty()) {
            saveScreenshot(display.color, width, height, options.screenshotPath);
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }
        if (options.turntableFrames > 0) {
            char name[32];
            std::snprintf(name, sizeof(name), "/frame_%04d.png", capturedFrames);
            saveScreenshot(display.color, width, height, options.turntableDir + name);
            if (++capturedFrames == options.turntableFrames) glfwSetWindowShouldClose(window, GLFW_TRUE);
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

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    destroyModel(model);
    destroyEnvironment(environment);
    destroyEnvironment(furnace);
    destroyIblPrograms(iblPrograms);
    glDeleteTextures(1, &brdfLut);
    destroyRenderTarget(hdr);
    destroyRenderTarget(display);
    glDeleteBuffers(1, &materialBuffer);
    glDeleteVertexArrays(1, &emptyVao);
    for (LiveProgram* program : livePrograms) glDeleteProgram(program->id);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_SUCCESS;
}