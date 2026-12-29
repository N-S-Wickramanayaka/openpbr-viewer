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
    int samples = 1;   // 1 = an ordinary texture, more = a multisample texture
};

// Creates the target, or recreates it when the size or sample count changed. Cheap to call every frame.
void resizeRenderTarget(RenderTarget& target, int width, int height, int samples, GLenum colorFormat, bool withDepth,
                        const char* label);

// The most samples per pixel this GPU supports for the HDR target's colour and depth formats.
int maxHdrSamples();
void destroyRenderTarget(RenderTarget& target);
