#include "RenderTarget.h"

#include <algorithm>
#include <cstdio>
#include <string>

void destroyRenderTarget(RenderTarget& target)
{
    glDeleteFramebuffers(1, &target.fbo);   // deleting 0 is a no-op, so this is safe on a fresh target
    glDeleteTextures(1, &target.color);
    glDeleteTextures(1, &target.depth);
    target = RenderTarget{};
}

// A multisample texture has no mipmaps, filtering or wrapping: shaders read its samples one by one.
static GLuint createAttachment(GLenum format, int width, int height, int samples)
{
    GLuint tex = 0;
    if (samples > 1) {
        glCreateTextures(GL_TEXTURE_2D_MULTISAMPLE, 1, &tex);
        glTextureStorage2DMultisample(tex, samples, format, width, height, GL_TRUE);
        return tex;
    }
    glCreateTextures(GL_TEXTURE_2D, 1, &tex);
    glTextureStorage2D(tex, 1, format, width, height);
    glTextureParameteri(tex, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTextureParameteri(tex, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTextureParameteri(tex, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(tex, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return tex;
}

int maxHdrSamples()
{
    GLint color = 1, depth = 1;   // glGetInternalformativ lists the supported counts, largest first
    glGetInternalformativ(GL_TEXTURE_2D_MULTISAMPLE, GL_RGBA16F, GL_SAMPLES, 1, &color);
    glGetInternalformativ(GL_TEXTURE_2D_MULTISAMPLE, GL_DEPTH_COMPONENT32F, GL_SAMPLES, 1, &depth);
    return std::max(1, std::min(color, depth));
}

void resizeRenderTarget(RenderTarget& target, int width, int height, int samples, GLenum colorFormat, bool withDepth,
                        const char* label)
{
    if (target.fbo && target.width == width && target.height == height && target.samples == samples) return;
    destroyRenderTarget(target);
    target.width = width;
    target.height = height;
    target.samples = samples;
    const std::string name = label;

    target.color = createAttachment(colorFormat, width, height, samples);
    glObjectLabel(GL_TEXTURE, target.color, -1, (name + " colour").c_str());

    glCreateFramebuffers(1, &target.fbo);
    glNamedFramebufferTexture(target.fbo, GL_COLOR_ATTACHMENT0, target.color, 0);
    if (withDepth) {
        target.depth = createAttachment(GL_DEPTH_COMPONENT32F, width, height, samples);
        glObjectLabel(GL_TEXTURE, target.depth, -1, (name + " depth").c_str());
        glNamedFramebufferTexture(target.fbo, GL_DEPTH_ATTACHMENT, target.depth, 0);
    }
    glObjectLabel(GL_FRAMEBUFFER, target.fbo, -1, (name + " target").c_str());

    if (glCheckNamedFramebufferStatus(target.fbo, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::fprintf(stderr, "%s framebuffer is incomplete\n", label);
    }
}
