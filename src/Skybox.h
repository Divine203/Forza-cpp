#pragma once

#include <glm/glm.hpp>

class Skybox
{
public:
    explicit Skybox(const glm::vec3& sunDirection);
    ~Skybox();

    Skybox(const Skybox&) = delete;
    Skybox& operator=(const Skybox&) = delete;

    void draw() const;

private:
    void createCubeMesh();
    void createDaytimeTexture(const glm::vec3& sunDirection);

    unsigned int vertexArray = 0;
    unsigned int vertexBuffer = 0;
    unsigned int indexBuffer = 0;
    unsigned int texture = 0;
};
