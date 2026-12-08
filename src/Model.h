#pragma once

#include <glm/glm.hpp>

#include <string>
#include <vector>

class Shader;

class Model
{
public:
    explicit Model(const std::string& path);
    ~Model();

    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    void draw(const Shader& shader, const glm::mat4& transform) const;

private:
    struct Vertex
    {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec2 textureCoordinates;
    };

    struct Mesh
    {
        unsigned int vertexArray = 0;
        unsigned int vertexBuffer = 0;
        unsigned int indexBuffer = 0;
        int indexCount = 0;
        int materialIndex = 0;
    };

    struct Material
    {
        glm::vec4 baseColor = glm::vec4(1.0f);
        int textureIndex = -1;
        bool doubleSided = false;
        bool blended = false;
    };

    void load(const std::string& path);

    std::vector<Mesh> meshes;
    std::vector<Material> materials;
    std::vector<unsigned int> textures;
};
