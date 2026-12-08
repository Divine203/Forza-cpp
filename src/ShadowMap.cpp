#include "ShadowMap.h"

#include <GL/glew.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

ShadowMap::ShadowMap(const std::string& shaderDirectory)
    : shader(shaderDirectory + "/shadow_depth.vert", shaderDirectory + "/shadow_depth.frag")
{
    glGenFramebuffers(1, &fbo);
    glGenTextures(1, &depthTextureArray);

    glBindTexture(GL_TEXTURE_2D_ARRAY, depthTextureArray);
    glTexImage3D(
        GL_TEXTURE_2D_ARRAY,
        0,
        GL_DEPTH_COMPONENT32F,
        resolution,
        resolution,
        cascadeCount,
        0,
        GL_DEPTH_COMPONENT,
        GL_FLOAT,
        nullptr);

    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float borderColor[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BORDER_COLOR, borderColor);

    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, depthTextureArray, 0, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("Shadow map framebuffer is incomplete.");

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

ShadowMap::~ShadowMap()
{
    if (fbo != 0)
        glDeleteFramebuffers(1, &fbo);
    if (depthTextureArray != 0)
        glDeleteTextures(1, &depthTextureArray);
}

void ShadowMap::update(
    const glm::mat4& cameraView,
    float fovRadians,
    float aspectRatio,
    const glm::vec3& sunDirection)
{
    const std::array<float, cascadeCount + 1> splitBounds = {0.1f, splits.x, splits.y, splits.z};
    const glm::vec3 lightDir = glm::normalize(sunDirection);
    const glm::vec3 up = std::abs(lightDir.y) < 0.99f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(0.0f, 0.0f, 1.0f);

    for (int cascade = 0; cascade < cascadeCount; ++cascade)
    {
        const glm::mat4 sliceProjection = glm::perspective(
            fovRadians,
            aspectRatio,
            splitBounds[cascade],
            splitBounds[cascade + 1]);
        const glm::mat4 inverseViewProj = glm::inverse(sliceProjection * cameraView);

        std::array<glm::vec3, 8> corners{};
        glm::vec3 center(0.0f);
        int cornerIndex = 0;
        for (int x = 0; x < 2; ++x)
        {
            for (int y = 0; y < 2; ++y)
            {
                for (int z = 0; z < 2; ++z)
                {
                    const glm::vec4 ndc(
                        x == 0 ? -1.0f : 1.0f,
                        y == 0 ? -1.0f : 1.0f,
                        z == 0 ? -1.0f : 1.0f,
                        1.0f);
                    glm::vec4 worldCorner = inverseViewProj * ndc;
                    worldCorner /= worldCorner.w;
                    corners[cornerIndex] = glm::vec3(worldCorner);
                    center += corners[cornerIndex];
                    ++cornerIndex;
                }
            }
        }
        center /= 8.0f;

        float radius = 0.0f;
        for (const glm::vec3& corner : corners)
            radius = std::max(radius, glm::length(corner - center));
        radius = std::ceil(radius * 16.0f) / 16.0f;

        texelSizes[cascade] = (2.0f * radius) / static_cast<float>(resolution);

        const float pullBack = radius + 300.0f;
        const glm::mat4 lightView = glm::lookAt(center + lightDir * pullBack, center, up);
        glm::mat4 lightProjection = glm::ortho(
            -radius, radius,
            -radius, radius,
            1.0f, pullBack * 2.0f);

        glm::mat4 shadowMatrix = lightProjection * lightView;
        glm::vec4 shadowOrigin = shadowMatrix * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
        shadowOrigin *= static_cast<float>(resolution) * 0.5f;
        const glm::vec4 roundedOrigin = glm::round(shadowOrigin);
        glm::vec4 roundOffset = roundedOrigin - shadowOrigin;
        roundOffset *= 2.0f / static_cast<float>(resolution);
        roundOffset.z = 0.0f;
        roundOffset.w = 0.0f;

        lightProjection[3] += roundOffset;
        matrices[cascade] = lightProjection * lightView;
    }
}

void ShadowMap::beginCascade(int cascadeIndex)
{
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, depthTextureArray, 0, cascadeIndex);
    glViewport(0, 0, resolution, resolution);
    glClear(GL_DEPTH_BUFFER_BIT);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.5f, 2.0f);

    shader.use();
    shader.setMat4("uLightSpaceMatrix", matrices[cascadeIndex]);
}

void ShadowMap::end()
{
    glDisable(GL_POLYGON_OFFSET_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

const Shader& ShadowMap::depthShader() const
{
    return shader;
}

unsigned int ShadowMap::textureArray() const
{
    return depthTextureArray;
}

const std::array<glm::mat4, ShadowMap::cascadeCount>& ShadowMap::lightSpaceMatrices() const
{
    return matrices;
}

glm::vec3 ShadowMap::cascadeSplits() const
{
    return splits;
}

glm::vec3 ShadowMap::cascadeTexelSizes() const
{
    return texelSizes;
}
