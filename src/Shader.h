#pragma once
#include <glad/gl.h>

#include <filesystem>
#include <string>
#include <vector>

struct WatchedFile {
    std::string path;
    std::filesystem::file_time_type time;   // when it had last been changed, noted just before we read it
};

// A vertex + fragment program that is rebuilt when one of its files changes on disk.
// The files may use  #include "other.glsl"  to paste in shared code; those files are watched too.
struct LiveProgram {
    GLuint id = 0;
    std::string vertPath, fragPath;
    std::vector<WatchedFile> files;   // every file read by the last build
    std::string error;                // the compiler's message, empty after a good build
};

// Builds the program. On failure it returns false, fills in `error`, and leaves the previous program in place.
bool buildProgram(LiveProgram& program);

// Rebuilds the program if any of its files changed. Cheap: it only asks the system for the files' times.
void rebuildIfChanged(LiveProgram& program);

// Compiles and links a compute shader. Returns 0 and prints the log on failure.
GLuint loadComputeProgram(const std::string& path);
