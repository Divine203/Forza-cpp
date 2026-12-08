#pragma once

#include <glm/glm.hpp>

#include <string>

class Skybox
{
public:
    Skybox(const glm::vec3& sunDirection, const std::string& shaderDirectory);
    ~Skybox();

    Skybox(const Skybox&) = delete;
    Skybox& operator=(const Skybox&) = delete;

    void draw() const;
    unsigned int irradianceTexture() const;
    unsigned int prefilterTexture() const;
    unsigned int brdfLutTexture() const;

private:
    void createCubeMesh();
    void createDaytimeTexture(const glm::vec3& sunDirection);
    void createIblTextures(const std::string& shaderDirectory);

    unsigned int vertexArray = 0;
    unsigned int vertexBuffer = 0;
    unsigned int indexBuffer = 0;
    unsigned int texture = 0;
    unsigned int irradianceMap = 0;
    unsigned int prefilterMap = 0;
    unsigned int brdfLut = 0;
};
