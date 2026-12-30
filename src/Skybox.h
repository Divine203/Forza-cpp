#pragma once

#include "Shader.h"

#include <glm/glm.hpp>

#include <string>

struct Atmosphere
{
    glm::vec3 sunDirection = glm::normalize(glm::vec3(-0.68f, 0.42f, -0.60f));
    glm::vec3 sunRadiance = glm::vec3(3.2f, 2.75f, 2.25f);
    glm::vec3 zenithColor = glm::vec3(0.011f, 0.105f, 0.546f);
    glm::vec3 horizonColor = glm::vec3(0.428f, 0.629f, 0.873f);
    glm::vec3 sunHazeColor = glm::vec3(1.29f, 0.78f, 0.38f);
};

class Skybox
{
public:
    Skybox(const Atmosphere& atmosphere, const std::string& shaderDirectory);
    ~Skybox();

    Skybox(const Skybox&) = delete;
    Skybox& operator=(const Skybox&) = delete;

    void updateAtmosphere(const Atmosphere& atmosphere);
    void draw() const;
    unsigned int environmentTexture() const;
    unsigned int irradianceTexture() const;
    unsigned int prefilterTexture() const;
    unsigned int brdfLutTexture() const;

private:
    void createCubeMesh();
    void updateDaytimeTexture(const Atmosphere& atmosphere);
    void bakeIblMaps();
    void bakeBrdfLut();

    Shader irradianceShader;
    Shader prefilterShader;
    Shader brdfShader;

    unsigned int vertexArray = 0;
    unsigned int vertexBuffer = 0;
    unsigned int indexBuffer = 0;
    unsigned int texture = 0;
    unsigned int irradianceMap = 0;
    unsigned int prefilterMap = 0;
    unsigned int brdfLut = 0;
    unsigned int captureFbo = 0;
};
