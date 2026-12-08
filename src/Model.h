#pragma once

#include <glm/glm.hpp>

#include <string>
#include <vector>

class Shader;

class Model
{
public:
    enum class Normalization
    {
        Vehicle,
        Prop
    };

    explicit Model(
        const std::string& path,
        Normalization normalization = Normalization::Vehicle,
        float targetSize = 5.5f);
    ~Model();

    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    void draw(const Shader& shader, const glm::mat4& transform) const;
    void drawShadow(const Shader& shader, const glm::mat4& transform) const;

    void uploadInstances(const std::vector<glm::mat4>& transforms);
    void drawInstanced(const Shader& shader, int instanceCount) const;
    void drawShadowInstanced(const Shader& shader, int instanceCount) const;

private:
    struct Vertex
    {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec2 textureCoordinates;
        glm::vec4 tangent;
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
        glm::vec3 emissiveFactor = glm::vec3(0.0f);
        float metallicFactor = 1.0f;
        float roughnessFactor = 1.0f;
        float normalScale = 1.0f;
        float occlusionStrength = 1.0f;
        float clearcoatFactor = 0.0f;
        float clearcoatRoughnessFactor = 0.0f;
        int baseColorTexture = -1;
        int metallicRoughnessTexture = -1;
        int normalTexture = -1;
        int occlusionTexture = -1;
        int emissiveTexture = -1;
        bool doubleSided = false;
        bool blended = false;
        bool alphaCutout = false;
    };

    void load(const std::string& path, Normalization normalization, float targetSize);
    void bindMaterial(const Shader& shader, const Material& material) const;

    std::vector<Mesh> meshes;
    std::vector<Material> materials;
    std::vector<unsigned int> textures;
    unsigned int instanceBuffer = 0;
    int uploadedInstanceCapacity = 0;
};
