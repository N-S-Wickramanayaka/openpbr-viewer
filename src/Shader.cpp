#include "Shader.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <system_error>
#include <utility>

static std::string g_errors;   // what went wrong in the build in progress

static void reportError(const std::string& text)
{
    std::fprintf(stderr, "%s\n", text.c_str());
    g_errors += text + "\n";
}

static std::filesystem::file_time_type changeTime(const std::string& path)
{
    std::error_code missing;   // editors may replace a file while saving: no time then, and we look again soon
    return std::filesystem::last_write_time(path, missing);
}

static std::string readFile(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        reportError("Cannot open " + path);
        return {};
    }
    std::stringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

// Reads a shader and pastes in every line of the form  #include "file.glsl"  (path relative to the shader).
// GLSL has no #include of its own. The #line directives keep compiler errors pointing at the right line, and
// number the files: 0 is the shader itself, 1 the first file it includes, and so on. `files` lists them.
static std::string loadShaderSource(const std::string& path, std::vector<WatchedFile>& files, int depth = 0)
{
    const std::string fileNumber = std::to_string(files.size());
    files.push_back({path, changeTime(path)});   // the time first: a save during the read then counts as a change
    const std::string text = readFile(path);
    if (text.empty() || depth > 4) return text;   // the depth limit stops a file that includes itself
    const std::string folder = path.substr(0, path.find_last_of("/\\") + 1);

    std::istringstream lines(text);
    std::string line, out;
    int lineNumber = 0;
    while (std::getline(lines, line)) {
        ++lineNumber;
        if (line.rfind("#include \"", 0) == 0) {
            const std::size_t start = line.find('"') + 1;
            const std::size_t end = line.find('"', start);
            const std::string includedNumber = std::to_string(files.size());
            const std::string included = loadShaderSource(folder + line.substr(start, end - start), files, depth + 1);
            if (included.empty()) return {};
            out += "#line 1 " + includedNumber + "\n" + included + "\n#line " + std::to_string(lineNumber + 1) + " " +
                   fileNumber + "\n";
        } else {
            out += line + "\n";
        }
    }
    return out;
}

static GLuint compileStage(GLenum stage, const std::string& path, std::vector<WatchedFile>& files)
{
    std::vector<WatchedFile> stageFiles;
    const std::string source = loadShaderSource(path, stageFiles);
    files.insert(files.end(), stageFiles.begin(), stageFiles.end());
    if (source.empty()) return 0;

    GLuint shader = glCreateShader(stage);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::string message = "Compile error in " + path + ":\n" + log;
        for (std::size_t i = 1; i < stageFiles.size(); ++i)
            message += "\n(file " + std::to_string(i) + " is " + stageFiles[i].path + ")";
        reportError(message);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

static GLuint linkProgram(const GLuint* shaders, int count, const std::string& name)
{
    GLuint program = glCreateProgram();
    for (int i = 0; i < count; ++i) glAttachShader(program, shaders[i]);
    glLinkProgram(program);
    for (int i = 0; i < count; ++i) glDeleteShader(shaders[i]);   // the program keeps what it needs

    GLint ok = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        reportError("Link error (" + name + "):\n" + log);
        glDeleteProgram(program);
        return 0;
    }
    glObjectLabel(GL_PROGRAM, program, -1, name.c_str());
    return program;
}

bool buildProgram(LiveProgram& program)
{
    g_errors.clear();
    program.files.clear();
    const GLuint vs = compileStage(GL_VERTEX_SHADER, program.vertPath, program.files);
    const GLuint fs = compileStage(GL_FRAGMENT_SHADER, program.fragPath, program.files);

    GLuint built = 0;
    if (vs && fs) {
        const GLuint shaders[2] = {vs, fs};
        built = linkProgram(shaders, 2, program.fragPath);
    } else {
        glDeleteShader(vs);   // deleting shader 0 is allowed and does nothing
        glDeleteShader(fs);
    }
    program.error = std::move(g_errors);
    if (!built) return false;
    glDeleteProgram(program.id);
    program.id = built;
    return true;
}

void rebuildIfChanged(LiveProgram& program)
{
    const bool changed = std::any_of(program.files.begin(), program.files.end(),
                                     [](const WatchedFile& file) { return changeTime(file.path) != file.time; });
    if (changed && buildProgram(program)) std::printf("Reloaded %s\n", program.fragPath.c_str());
}

GLuint loadComputeProgram(const std::string& path)
{
    std::vector<WatchedFile> files;
    GLuint cs = compileStage(GL_COMPUTE_SHADER, path, files);
    if (!cs) return 0;
    return linkProgram(&cs, 1, path);
}
