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
