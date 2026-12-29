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
        "  --set NAME=VALUE      an OpenPBR parameter, e.g. base_metalness=1 or base_color=0.9,0.6,0.3; can be repeated\n"
        "  --msaa N              samples per pixel for smooth edges: 1 (off), 2, 4 or 8 (default 4)\n"
        "  --yaw DEG             orbit around the model, as the Sample Viewer's yaw= parameter\n"
        "  --pitch DEG           orbit up or down, as its pitch= parameter\n"
        "  --distance N          zoom, as its distance= parameter (positive = further away)\n"
        "  --exposure EV         exposure in stops (default 0)\n"
        "  --tonemap NAME        neutral, aces or none (default neutral)\n"
        "  --blur X              background blur from 0 to 1 (default 0.6)\n"
        "  --no-background       black background\n"
        "  --match-khronos       copy the Sample Viewer's gamma and background shortcuts, for comparisons\n"
        "  --view NAME           lit, basecolor, metallic, roughness, normal, occlusion, emissive,\n"
        "                        uv, diffuse, specular or direct (default lit)\n"
        "  --screenshot FILE     render one frame, save it as a PNG and quit\n"
        "  --turntable N         save N frames of one full turn of the model and quit\n"
        "  --turntable-dir DIR   where the turntable frames go (default: turntable)\n");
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
        if (std::strcmp(arg, "--match-khronos") == 0) {
            options.matchKhronos = true;
            options.samples = 1;   // the Sample Viewer does not smooth edges
            continue;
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
        float number = 0.0f;
        bool ok = true;
        if (std::strcmp(arg, "--env") == 0) {
            options.environmentPath = value;
        } else if (std::strcmp(arg, "--size") == 0) {
            ok = toSize(value, options.width, options.height);
            options.sizeGiven = ok;
        } else if (std::strcmp(arg, "--set") == 0) {
            options.materialSettings.push_back(value);
        } else if (std::strcmp(arg, "--msaa") == 0) {
            ok = toFloat(value, number) && (number == 1.0f || number == 2.0f || number == 4.0f || number == 8.0f);
            options.samples = static_cast<int>(number);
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
        } else if (std::strcmp(arg, "--turntable") == 0) {
            ok = toFloat(value, number) && number >= 1.0f;
            options.turntableFrames = static_cast<int>(number);
        } else if (std::strcmp(arg, "--turntable-dir") == 0) {
            options.turntableDir = value;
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
