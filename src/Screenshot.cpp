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
