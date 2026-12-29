#pragma once
#include <string>
#include <vector>

// Settings from the command line. Every capture setting has one, so a screenshot can be repeated exactly.
struct Options {
    std::string modelPath;         // empty: DamagedHelmet
    std::string environmentPath;   // empty: Cannon Exterior
    std::vector<std::string> materialSettings;   // --set: OpenPBR parameters for every material, as "name=value"
    int width = 1280;              // render size, and the window's starting size
    int height = 720;
    bool sizeGiven = false;        // --size given: render at that size even if the window is smaller
    int samples = 4;               // samples per pixel for smooth edges; 1 = off, for comparisons with the Sample Viewer
    float yawDegrees = 0.0f;       // camera offsets, same meaning as the Sample Viewer's URL parameters
    float pitchDegrees = 0.0f;
    float distance = 0.0f;
    float exposureEV = 0.0f;
    int toneMapper = 0;            // 0 Khronos PBR Neutral, 1 ACES, 2 none
    float backgroundBlur = 0.6f;   // the Sample Viewer's default
    bool showBackground = true;
    bool matchKhronos = false;     // copy two shortcuts of the Khronos Sample Viewer: for comparisons only
    int view = 0;                  // index into the View list
    std::string screenshotPath;    // set: render one frame, save it, quit
    int turntableFrames = 0;       // above 0: save this many frames of one full turn, then quit
    std::string turntableDir = "turntable";
};

// Returns false after printing a message when the arguments are wrong or --help was given.
bool parseOptions(int argc, char** argv, Options& options);
