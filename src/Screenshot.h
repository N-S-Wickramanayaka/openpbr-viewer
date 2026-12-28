#pragma once
#include <glad/gl.h>

#include <string>

// Saves an 8-bit RGBA texture as a PNG file, creating missing folders. Returns false on failure.
bool saveScreenshot(GLuint texture, int width, int height, const std::string& path);

// A file name made from the current time, such as screenshots/viewer-2026-12-28-153012.png
std::string timestampedScreenshotPath();
