#include "PostProcessor.h"

#include <GL/glew.h>
#include <glm/glm.hpp>

#include <algorithm>
#include <stdexcept>

namespace
{
std::string joinPath(const std::string& directory, const std::string& fileName)
{
    return directory + "/" + fileName;
}
}

PostProcessor::PostProcessor(const std::string& shaderDirectory)
    : downsampleShader(joinPath(shaderDirectory, "fullscreen.vert"), joinPath(shaderDirectory, "bloom_downsample.frag")),
      upsampleShader(joinPath(shaderDirectory, "fullscreen.vert"), joinPath(shaderDirectory, "bloom_upsample.frag")),
      compositeShader(joinPath(shaderDirectory, "fullscreen.vert"), joinPath(shaderDirectory, "postprocess.frag"))
{
    int maxSamples = 1;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    sampleCount = std::clamp(4, 1, maxSamples);

    glGenVertexArrays(1, &fullscreenVao);
}

PostProcessor::~PostProcessor()
{
    destroyTargets();
    if (fullscreenVao != 0)
        glDeleteVertexArrays(1, &fullscreenVao);
}

void PostProcessor::beginScene(int width, int height)
{
    if (width <= 0 || height <= 0)
        return;

    ensureTargets(width, height);

    glBindFramebuffer(GL_FRAMEBUFFER, msaaFbo);
    glViewport(0, 0, targetWidth, targetHeight);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
}

void PostProcessor::endSceneAndPresent(int width, int height, float speedFactor)
{
    if (width <= 0 || height <= 0 || msaaFbo == 0)
        return;

    glBindFramebuffer(GL_READ_FRAMEBUFFER, msaaFbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, hdrFbo);
    glBlitFramebuffer(
        0, 0, targetWidth, targetHeight,
        0, 0, targetWidth, targetHeight,
        GL_COLOR_BUFFER_BIT,
        GL_NEAREST);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(fullscreenVao);

    // Downsample HDR buffer through bloom mip chain
    downsampleShader.use();
    downsampleShader.setInt("uSourceTexture", 0);
    downsampleShader.setFloat("uThreshold", 1.15f);
    downsampleShader.setFloat("uSoftKnee", 0.50f);

    unsigned int sourceTexture = hdrColorTexture;
    int sourceWidth = targetWidth;
    int sourceHeight = targetHeight;

    for (int i = 0; i < bloomMipCount; ++i)
    {
        const BloomMip& mip = bloomMips[i];
        glBindFramebuffer(GL_FRAMEBUFFER, mip.fbo);
        glViewport(0, 0, mip.width, mip.height);

        downsampleShader.setInt("uMipLevel", i);
        downsampleShader.setVec2("uSourceTexelSize", glm::vec2(1.0f / sourceWidth, 1.0f / sourceHeight));

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sourceTexture);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        sourceTexture = mip.texture;
        sourceWidth = mip.width;
        sourceHeight = mip.height;
    }

    // Progressive additive upsample from smallest mip up to mip 0
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glBlendEquation(GL_FUNC_ADD);

    upsampleShader.use();
    upsampleShader.setInt("uSourceTexture", 0);

    for (int i = bloomMipCount - 1; i > 0; --i)
    {
        const BloomMip& mip = bloomMips[i];
        const BloomMip& nextMip = bloomMips[i - 1];

        glBindFramebuffer(GL_FRAMEBUFFER, nextMip.fbo);
        glViewport(0, 0, nextMip.width, nextMip.height);

        upsampleShader.setVec2("uFilterRadius", glm::vec2(1.5f / mip.width, 1.5f / mip.height));

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, mip.texture);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }

    glDisable(GL_BLEND);

    // Final composite + ACES Filmic tone mapping + gamma encoding to backbuffer
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);

    compositeShader.use();
    compositeShader.setInt("uHdrBuffer", 0);
    compositeShader.setInt("uBloomBuffer", 1);
    compositeShader.setFloat("uExposure", 1.05f);
    compositeShader.setFloat("uBloomStrength", 0.035f);
    compositeShader.setFloat("uSpeedFactor", std::clamp(speedFactor, 0.0f, 1.0f));

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, hdrColorTexture);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bloomMips[0].texture);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

void PostProcessor::ensureTargets(int width, int height)
{
    if (width == targetWidth && height == targetHeight && msaaFbo != 0)
        return;

    destroyTargets();

    targetWidth = width;
    targetHeight = height;

    glGenFramebuffers(1, &msaaFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, msaaFbo);

    glGenTextures(1, &msaaColorTexture);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, msaaColorTexture);
    glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, sampleCount, GL_RGBA16F, targetWidth, targetHeight, GL_TRUE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE, msaaColorTexture, 0);

    glGenRenderbuffers(1, &msaaDepthRbo);
    glBindRenderbuffer(GL_RENDERBUFFER, msaaDepthRbo);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, sampleCount, GL_DEPTH24_STENCIL8, targetWidth, targetHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, msaaDepthRbo);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("MSAA HDR framebuffer is incomplete.");

    glGenFramebuffers(1, &hdrFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, hdrFbo);

    glGenTextures(1, &hdrColorTexture);
    glBindTexture(GL_TEXTURE_2D, hdrColorTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, targetWidth, targetHeight, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, hdrColorTexture, 0);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("Resolved HDR framebuffer is incomplete.");

    int mipWidth = targetWidth;
    int mipHeight = targetHeight;
    for (int i = 0; i < bloomMipCount; ++i)
    {
        mipWidth = std::max(1, mipWidth / 2);
        mipHeight = std::max(1, mipHeight / 2);

        BloomMip& mip = bloomMips[i];
        mip.width = mipWidth;
        mip.height = mipHeight;

        glGenFramebuffers(1, &mip.fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, mip.fbo);

        glGenTextures(1, &mip.texture);
        glBindTexture(GL_TEXTURE_2D, mip.texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, mip.width, mip.height, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mip.texture, 0);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("Bloom mip framebuffer is incomplete.");
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void PostProcessor::destroyTargets()
{
    for (BloomMip& mip : bloomMips)
    {
        if (mip.fbo != 0)
            glDeleteFramebuffers(1, &mip.fbo);
        if (mip.texture != 0)
            glDeleteTextures(1, &mip.texture);
        mip = BloomMip{};
    }

    if (hdrFbo != 0)
    {
        glDeleteFramebuffers(1, &hdrFbo);
        hdrFbo = 0;
    }
    if (hdrColorTexture != 0)
    {
        glDeleteTextures(1, &hdrColorTexture);
        hdrColorTexture = 0;
    }
    if (msaaFbo != 0)
    {
        glDeleteFramebuffers(1, &msaaFbo);
        msaaFbo = 0;
    }
    if (msaaColorTexture != 0)
    {
        glDeleteTextures(1, &msaaColorTexture);
        msaaColorTexture = 0;
    }
    if (msaaDepthRbo != 0)
    {
        glDeleteRenderbuffers(1, &msaaDepthRbo);
        msaaDepthRbo = 0;
    }

    targetWidth = 0;
    targetHeight = 0;
}
