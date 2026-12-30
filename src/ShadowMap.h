#pragma once

#include "Shader.h"

#include <glm/glm.hpp>

#include <array>
#include <string>

class ShadowMap
{
public:
    static constexpr int cascadeCount = 3;
    static constexpr int resolution = 2048;

    explicit ShadowMap(const std::string& shaderDirectory);
    ~ShadowMap();

    ShadowMap(const ShadowMap&) = delete;
    ShadowMap& operator=(const ShadowMap&) = delete;

    void update(
        const glm::mat4& cameraView,
        float fovRadians,
        float aspectRatio,
        const glm::vec3& sunDirection);

    void beginCascade(int cascadeIndex);
    void end();

    const Shader& depthShader() const;
    unsigned int textureArray() const;
    const std::array<glm::mat4, cascadeCount>& lightSpaceMatrices() const;
    glm::vec3 cascadeSplits() const;
    glm::vec3 cascadeTexelSizes() const;

private:
    Shader shader;
    unsigned int fbo = 0;
    unsigned int depthTextureArray = 0;
    std::array<glm::mat4, cascadeCount> matrices{};
    glm::vec3 splits = glm::vec3(28.0f, 140.0f, 650.0f);
    glm::vec3 texelSizes = glm::vec3(0.03f, 0.15f, 0.65f);
};
