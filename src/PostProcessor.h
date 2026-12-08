#pragma once

#include "Shader.h"

#include <array>
#include <string>

class PostProcessor
{
public:
    explicit PostProcessor(const std::string& shaderDirectory);
    ~PostProcessor();

    PostProcessor(const PostProcessor&) = delete;
    PostProcessor& operator=(const PostProcessor&) = delete;

    void beginScene(int width, int height);
    void endSceneAndPresent(int width, int height, float speedFactor = 0.0f);

private:
    static constexpr int bloomMipCount = 5;

    struct BloomMip
    {
        unsigned int fbo = 0;
        unsigned int texture = 0;
        int width = 0;
        int height = 0;
    };

    void ensureTargets(int width, int height);
    void destroyTargets();

    Shader downsampleShader;
    Shader upsampleShader;
    Shader compositeShader;

    unsigned int fullscreenVao = 0;
    unsigned int msaaFbo = 0;
    unsigned int msaaColorTexture = 0;
    unsigned int msaaDepthRbo = 0;
    unsigned int hdrFbo = 0;
    unsigned int hdrColorTexture = 0;
    std::array<BloomMip, bloomMipCount> bloomMips{};

    int targetWidth = 0;
    int targetHeight = 0;
    int sampleCount = 4;
};
