#include "Skybox.h"

#include "Shader.h"

#include <GL/glew.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace
{
glm::vec3 directionForFace(int face, float u, float v)
{
    switch (face)
    {
        case 0: return glm::vec3(1.0f, -v, -u);
        case 1: return glm::vec3(-1.0f, -v, u);
        case 2: return glm::vec3(u, 1.0f, v);
        case 3: return glm::vec3(u, -1.0f, -v);
        case 4: return glm::vec3(u, -v, 1.0f);
        case 5: return glm::vec3(-u, -v, -1.0f);
        default: return glm::vec3(0.0f, 1.0f, 0.0f);
    }
}
}

Skybox::Skybox(const glm::vec3& sunDirection, const std::string& shaderDirectory)
{
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    createCubeMesh();
    createDaytimeTexture(sunDirection);
    createIblTextures(shaderDirectory);
}

Skybox::~Skybox()
{
    glDeleteVertexArrays(1, &vertexArray);
    glDeleteBuffers(1, &vertexBuffer);
    glDeleteBuffers(1, &indexBuffer);
    glDeleteTextures(1, &texture);
    if (irradianceMap != 0)
        glDeleteTextures(1, &irradianceMap);
    if (prefilterMap != 0)
        glDeleteTextures(1, &prefilterMap);
    if (brdfLut != 0)
        glDeleteTextures(1, &brdfLut);
}

unsigned int Skybox::irradianceTexture() const
{
    return irradianceMap;
}

unsigned int Skybox::prefilterTexture() const
{
    return prefilterMap;
}

unsigned int Skybox::brdfLutTexture() const
{
    return brdfLut;
}

void Skybox::draw() const
{
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, texture);
    glBindVertexArray(vertexArray);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);

    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
}

void Skybox::createCubeMesh()
{
    const std::array<glm::vec3, 8> vertices = {
        glm::vec3(-1.0f, -1.0f, -1.0f),
        glm::vec3(1.0f, -1.0f, -1.0f),
        glm::vec3(1.0f, 1.0f, -1.0f),
        glm::vec3(-1.0f, 1.0f, -1.0f),
        glm::vec3(-1.0f, -1.0f, 1.0f),
        glm::vec3(1.0f, -1.0f, 1.0f),
        glm::vec3(1.0f, 1.0f, 1.0f),
        glm::vec3(-1.0f, 1.0f, 1.0f)
    };

    const std::array<unsigned int, 36> indices = {
        0, 3, 2, 0, 2, 1,
        1, 2, 6, 1, 6, 5,
        5, 6, 7, 5, 7, 4,
        4, 7, 3, 4, 3, 0,
        3, 7, 6, 3, 6, 2,
        4, 0, 1, 4, 1, 5
    };

    glGenVertexArrays(1, &vertexArray);
    glGenBuffers(1, &vertexBuffer);
    glGenBuffers(1, &indexBuffer);

    glBindVertexArray(vertexArray);

    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
}

void Skybox::createDaytimeTexture(const glm::vec3& sunDirection)
{
    constexpr int resolution = 512;
    const glm::vec3 horizonColor = glm::pow(glm::vec3(0.72f, 0.86f, 0.96f), glm::vec3(2.2f));
    const glm::vec3 zenithColor = glm::pow(glm::vec3(0.16f, 0.42f, 0.78f), glm::vec3(2.2f));
    const glm::vec3 lowerSkyColor = glm::pow(glm::vec3(0.20f, 0.22f, 0.20f), glm::vec3(2.2f));

    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_CUBE_MAP, texture);

    std::vector<float> pixels(resolution * resolution * 3);

    for (int face = 0; face < 6; ++face)
    {
        for (int y = 0; y < resolution; ++y)
        {
            for (int x = 0; x < resolution; ++x)
            {
                const float u = 2.0f * (x + 0.5f) / resolution - 1.0f;
                const float v = 2.0f * (y + 0.5f) / resolution - 1.0f;
                const glm::vec3 direction = glm::normalize(directionForFace(face, u, v));

                const float elevation = glm::clamp(direction.y, 0.0f, 1.0f);
                glm::vec3 color = glm::mix(horizonColor, zenithColor, std::pow(elevation, 0.45f));

                if (direction.y < 0.0f)
                {
                    const float lowerBlend = glm::clamp(-direction.y * 4.0f, 0.0f, 1.0f);
                    color = glm::mix(horizonColor, lowerSkyColor, std::pow(lowerBlend, 0.65f));
                }

                const float sunAmount = glm::max(glm::dot(direction, sunDirection), 0.0f);
                const float sunGlow = std::pow(sunAmount, 48.0f) * 1.4f;
                const float sunCoreGlow = std::pow(sunAmount, 512.0f) * 4.5f;
                const float sunDisc = glm::smoothstep(0.9994f, 0.9998f, sunAmount) * 14.0f;
                color += glm::vec3(1.0f, 0.86f, 0.62f) * (sunGlow + sunCoreGlow + sunDisc);

                const int pixelIndex = (y * resolution + x) * 3;
                pixels[pixelIndex] = color.r;
                pixels[pixelIndex + 1] = color.g;
                pixels[pixelIndex + 2] = color.b;
            }
        }

        glTexImage2D(
            GL_TEXTURE_CUBE_MAP_POSITIVE_X + face,
            0,
            GL_RGB16F,
            resolution,
            resolution,
            0,
            GL_RGB,
            GL_FLOAT,
            pixels.data());
    }

    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
}

void Skybox::createIblTextures(const std::string& shaderDirectory)
{
    const std::string cubemapVert = shaderDirectory + "/ibl_cubemap.vert";
    const std::string irradianceFrag = shaderDirectory + "/ibl_irradiance.frag";
    const std::string prefilterFrag = shaderDirectory + "/ibl_prefilter.frag";
    const std::string fullscreenVert = shaderDirectory + "/fullscreen.vert";
    const std::string brdfFrag = shaderDirectory + "/ibl_brdf.frag";

    Shader irradianceShader(cubemapVert, irradianceFrag);
    Shader prefilterShader(cubemapVert, prefilterFrag);
    Shader brdfShader(fullscreenVert, brdfFrag);

    const glm::mat4 captureProjection = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 10.0f);
    const std::array<glm::mat4, 6> captureViews = {
        glm::lookAt(glm::vec3(0.0f), glm::vec3( 1.0f,  0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
        glm::lookAt(glm::vec3(0.0f), glm::vec3(-1.0f,  0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
        glm::lookAt(glm::vec3(0.0f), glm::vec3( 0.0f,  1.0f,  0.0f), glm::vec3(0.0f,  0.0f,  1.0f)),
        glm::lookAt(glm::vec3(0.0f), glm::vec3( 0.0f, -1.0f,  0.0f), glm::vec3(0.0f,  0.0f, -1.0f)),
        glm::lookAt(glm::vec3(0.0f), glm::vec3( 0.0f,  0.0f,  1.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
        glm::lookAt(glm::vec3(0.0f), glm::vec3( 0.0f,  0.0f, -1.0f), glm::vec3(0.0f, -1.0f,  0.0f))
    };

    unsigned int captureFbo = 0;
    glGenFramebuffers(1, &captureFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, captureFbo);

    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);

    // 1. Irradiance cubemap (32x32)
    constexpr int irradianceSize = 32;
    glGenTextures(1, &irradianceMap);
    glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceMap);
    for (int face = 0; face < 6; ++face)
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_RGB16F, irradianceSize, irradianceSize, 0, GL_RGB, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    irradianceShader.use();
    irradianceShader.setInt("uEnvironmentMap", 0);
    irradianceShader.setMat4("uProjection", captureProjection);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, texture);

    glViewport(0, 0, irradianceSize, irradianceSize);
    glBindVertexArray(vertexArray);
    for (int face = 0; face < 6; ++face)
    {
        irradianceShader.setMat4("uView", captureViews[face]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, irradianceMap, 0);
        glClear(GL_COLOR_BUFFER_BIT);
        glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
    }

    // 2. Prefiltered specular cubemap (128x128, 5 mip levels)
    constexpr int prefilterSize = 128;
    constexpr int maxMipLevels = 5;
    glGenTextures(1, &prefilterMap);
    glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterMap);
    for (int face = 0; face < 6; ++face)
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_RGB16F, prefilterSize, prefilterSize, 0, GL_RGB, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

    prefilterShader.use();
    prefilterShader.setInt("uEnvironmentMap", 0);
    prefilterShader.setMat4("uProjection", captureProjection);
    prefilterShader.setFloat("uEnvResolution", 512.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, texture);

    for (int mip = 0; mip < maxMipLevels; ++mip)
    {
        const int mipSize = prefilterSize >> mip;
        glViewport(0, 0, mipSize, mipSize);
        const float roughness = static_cast<float>(mip) / static_cast<float>(maxMipLevels - 1);
        prefilterShader.setFloat("uRoughness", roughness);

        for (int face = 0; face < 6; ++face)
        {
            prefilterShader.setMat4("uView", captureViews[face]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, prefilterMap, mip);
            glClear(GL_COLOR_BUFFER_BIT);
            glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
        }
    }

    // 3. BRDF integration LUT (512x512)
    constexpr int brdfSize = 512;
    glGenTextures(1, &brdfLut);
    glBindTexture(GL_TEXTURE_2D, brdfLut);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16F, brdfSize, brdfSize, 0, GL_RG, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    unsigned int emptyVao = 0;
    glGenVertexArrays(1, &emptyVao);
    glBindVertexArray(emptyVao);

    glViewport(0, 0, brdfSize, brdfSize);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, brdfLut, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    brdfShader.use();
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glBindVertexArray(0);
    glDeleteVertexArrays(1, &emptyVao);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &captureFbo);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}
