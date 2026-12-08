#include "Model.h"

#include "Shader.h"

#include <GL/glew.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <tiny_gltf.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>

namespace
{
std::vector<float> readFloats(const tinygltf::Model& model, int accessorIndex)
{
    const tinygltf::Accessor& accessor = model.accessors[accessorIndex];
    const tinygltf::BufferView& bufferView = model.bufferViews[accessor.bufferView];
    const tinygltf::Buffer& buffer = model.buffers[bufferView.buffer];

    if (accessor.componentType != TINYGLTF_COMPONENT_TYPE_FLOAT)
        throw std::runtime_error("Only floating-point glTF vertex attributes are supported.");

    const int componentCount = tinygltf::GetNumComponentsInType(accessor.type);
    const size_t elementSize = componentCount * sizeof(float);
    const size_t stride = bufferView.byteStride == 0 ? elementSize : bufferView.byteStride;
    const unsigned char* start = buffer.data.data() + bufferView.byteOffset + accessor.byteOffset;

    std::vector<float> values(accessor.count * componentCount);
    for (size_t element = 0; element < accessor.count; ++element)
    {
        std::memcpy(
            values.data() + element * componentCount,
            start + element * stride,
            elementSize);
    }

    return values;
}

std::vector<unsigned int> readIndices(const tinygltf::Model& model, int accessorIndex)
{
    const tinygltf::Accessor& accessor = model.accessors[accessorIndex];
    const tinygltf::BufferView& bufferView = model.bufferViews[accessor.bufferView];
    const tinygltf::Buffer& buffer = model.buffers[bufferView.buffer];

    const size_t componentSize = tinygltf::GetComponentSizeInBytes(accessor.componentType);
    const size_t stride = bufferView.byteStride == 0 ? componentSize : bufferView.byteStride;
    const unsigned char* start = buffer.data.data() + bufferView.byteOffset + accessor.byteOffset;

    std::vector<unsigned int> indices(accessor.count);
    for (size_t index = 0; index < accessor.count; ++index)
    {
        const unsigned char* source = start + index * stride;
        if (accessor.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE)
        {
            indices[index] = *source;
        }
        else if (accessor.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT)
        {
            uint16_t value = 0;
            std::memcpy(&value, source, sizeof(value));
            indices[index] = value;
        }
        else if (accessor.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT)
        {
            uint32_t value = 0;
            std::memcpy(&value, source, sizeof(value));
            indices[index] = value;
        }
        else
        {
            throw std::runtime_error("Unsupported glTF index format.");
        }
    }

    return indices;
}

glm::mat4 nodeTransform(const tinygltf::Node& node)
{
    if (node.matrix.size() == 16)
    {
        glm::mat4 transform(1.0f);
        for (int column = 0; column < 4; ++column)
        {
            for (int row = 0; row < 4; ++row)
                transform[column][row] = static_cast<float>(node.matrix[column * 4 + row]);
        }
        return transform;
    }

    glm::mat4 transform(1.0f);
    if (node.translation.size() == 3)
    {
        transform = glm::translate(transform, glm::vec3(
            static_cast<float>(node.translation[0]),
            static_cast<float>(node.translation[1]),
            static_cast<float>(node.translation[2])));
    }

    if (node.rotation.size() == 4)
    {
        const glm::quat rotation(
            static_cast<float>(node.rotation[3]),
            static_cast<float>(node.rotation[0]),
            static_cast<float>(node.rotation[1]),
            static_cast<float>(node.rotation[2]));
        transform *= glm::mat4_cast(rotation);
    }

    if (node.scale.size() == 3)
    {
        transform = glm::scale(transform, glm::vec3(
            static_cast<float>(node.scale[0]),
            static_cast<float>(node.scale[1]),
            static_cast<float>(node.scale[2])));
    }

    return transform;
}
}

Model::Model(const std::string& path)
{
    load(path);
}

Model::~Model()
{
    for (const Mesh& mesh : meshes)
    {
        glDeleteVertexArrays(1, &mesh.vertexArray);
        glDeleteBuffers(1, &mesh.vertexBuffer);
        glDeleteBuffers(1, &mesh.indexBuffer);
    }

    if (!textures.empty())
        glDeleteTextures(static_cast<int>(textures.size()), textures.data());
}

void Model::load(const std::string& path)
{
    tinygltf::TinyGLTF loader;
    tinygltf::Model source;
    std::string error;
    std::string warning;

    if (!loader.LoadBinaryFromFile(&source, &error, &warning, path))
        throw std::runtime_error("Could not load " + path + ": " + error);

    if (!warning.empty())
        std::cout << "Model warning: " << warning << '\n';

    materials.resize(source.materials.size() + 1);
    for (size_t index = 0; index < source.materials.size(); ++index)
    {
        const tinygltf::Material& sourceMaterial = source.materials[index];
        Material& material = materials[index + 1];
        material.doubleSided = sourceMaterial.doubleSided;
        material.blended = sourceMaterial.alphaMode == "BLEND";

        const auto& color = sourceMaterial.pbrMetallicRoughness.baseColorFactor;
        if (color.size() == 4)
        {
            material.baseColor = glm::vec4(
                static_cast<float>(color[0]),
                static_cast<float>(color[1]),
                static_cast<float>(color[2]),
                static_cast<float>(color[3]));
        }

        const int textureIndex = sourceMaterial.pbrMetallicRoughness.baseColorTexture.index;
        if (textureIndex >= 0 && textureIndex < static_cast<int>(source.textures.size()))
            material.textureIndex = source.textures[textureIndex].source;
    }

    textures.resize(source.images.size());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    for (size_t index = 0; index < source.images.size(); ++index)
    {
        const tinygltf::Image& image = source.images[index];
        if (image.width <= 0 || image.height <= 0 || image.image.empty())
            continue;

        glGenTextures(1, &textures[index]);
        glBindTexture(GL_TEXTURE_2D, textures[index]);

        std::vector<unsigned char> rgbaPixels;
        const unsigned char* uploadData = image.image.data();
        if (image.component == 3)
        {
            const size_t pixelCount = static_cast<size_t>(image.width) * static_cast<size_t>(image.height);
            rgbaPixels.resize(pixelCount * 4);
            for (size_t pixel = 0; pixel < pixelCount; ++pixel)
            {
                rgbaPixels[pixel * 4 + 0] = uploadData[pixel * 3 + 0];
                rgbaPixels[pixel * 4 + 1] = uploadData[pixel * 3 + 1];
                rgbaPixels[pixel * 4 + 2] = uploadData[pixel * 3 + 2];
                rgbaPixels[pixel * 4 + 3] = 255;
            }
            uploadData = rgbaPixels.data();
        }

        const GLenum format = (image.component == 4 || image.component == 3) ? GL_RGBA : GL_RED;
        const GLenum internalFormat = (image.component == 4 || image.component == 3) ? GL_SRGB8_ALPHA8 : GL_R8;
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            internalFormat,
            image.width,
            image.height,
            0,
            format,
            GL_UNSIGNED_BYTE,
            uploadData);
        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }

    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    struct RawMesh
    {
        std::vector<Vertex> vertices;
        std::vector<unsigned int> indices;
        int materialIndex = 0;
    };

    std::vector<RawMesh> rawMeshes;

    std::function<void(int, const glm::mat4&)> processNode =
        [&](int nodeIndex, const glm::mat4& parentTransform) {
            const tinygltf::Node& node = source.nodes[nodeIndex];
            const glm::mat4 worldTransform = parentTransform * nodeTransform(node);
            const glm::mat3 normalTransform = glm::transpose(glm::inverse(glm::mat3(worldTransform)));

            if (node.mesh >= 0)
            {
                const tinygltf::Mesh& sourceMesh = source.meshes[node.mesh];
                for (const tinygltf::Primitive& primitive : sourceMesh.primitives)
                {
                    if (primitive.mode != TINYGLTF_MODE_TRIANGLES)
                        continue;

                    RawMesh mesh;
                    mesh.materialIndex = primitive.material >= 0 ? primitive.material + 1 : 0;

                    const std::vector<float> positions = readFloats(source, primitive.attributes.at("POSITION"));
                    const bool hasNormals = primitive.attributes.find("NORMAL") != primitive.attributes.end();
                    const bool hasTextureCoordinates = primitive.attributes.find("TEXCOORD_0") != primitive.attributes.end();
                    const std::vector<float> normals = hasNormals
                        ? readFloats(source, primitive.attributes.at("NORMAL"))
                        : std::vector<float>();
                    const std::vector<float> textureCoordinates = hasTextureCoordinates
                        ? readFloats(source, primitive.attributes.at("TEXCOORD_0"))
                        : std::vector<float>();

                    const size_t vertexCount = positions.size() / 3;
                    mesh.vertices.reserve(vertexCount);

                    for (size_t vertexIndex = 0; vertexIndex < vertexCount; ++vertexIndex)
                    {
                        const glm::vec3 position(
                            positions[vertexIndex * 3],
                            positions[vertexIndex * 3 + 1],
                            positions[vertexIndex * 3 + 2]);

                        glm::vec3 normal(0.0f, 1.0f, 0.0f);
                        if (hasNormals)
                        {
                            normal = glm::vec3(
                                normals[vertexIndex * 3],
                                normals[vertexIndex * 3 + 1],
                                normals[vertexIndex * 3 + 2]);
                        }

                        glm::vec2 textureCoordinate(0.0f);
                        if (hasTextureCoordinates)
                        {
                            textureCoordinate = glm::vec2(
                                textureCoordinates[vertexIndex * 2],
                                textureCoordinates[vertexIndex * 2 + 1]);
                        }

                        Vertex vertex;
                        vertex.position = glm::vec3(worldTransform * glm::vec4(position, 1.0f));
                        vertex.normal = glm::normalize(normalTransform * normal);
                        vertex.textureCoordinates = textureCoordinate;
                        mesh.vertices.push_back(vertex);
                    }

                    mesh.indices = primitive.indices >= 0
                        ? readIndices(source, primitive.indices)
                        : std::vector<unsigned int>();

                    if (mesh.indices.empty())
                    {
                        mesh.indices.resize(vertexCount);
                        for (size_t index = 0; index < vertexCount; ++index)
                            mesh.indices[index] = static_cast<unsigned int>(index);
                    }

                    rawMeshes.push_back(std::move(mesh));
                }
            }

            for (int child : node.children)
                processNode(child, worldTransform);
        };

    const tinygltf::Scene& scene = source.scenes[source.defaultScene >= 0 ? source.defaultScene : 0];
    for (int rootNode : scene.nodes)
        processNode(rootNode, glm::mat4(1.0f));

    if (rawMeshes.empty())
        throw std::runtime_error("The model contains no triangle meshes: " + path);

    glm::vec3 minimum(std::numeric_limits<float>::max());
    glm::vec3 maximum(std::numeric_limits<float>::lowest());
    for (const RawMesh& mesh : rawMeshes)
    {
        for (const Vertex& vertex : mesh.vertices)
        {
            minimum = glm::min(minimum, vertex.position);
            maximum = glm::max(maximum, vertex.position);
        }
    }

    const glm::vec3 dimensions = maximum - minimum;
    const float sourceLength = std::max(dimensions.x, dimensions.z);
    if (sourceLength <= 0.0f)
        throw std::runtime_error("The model has invalid dimensions: " + path);

    const float scale = 5.5f / sourceLength;
    const glm::vec3 center(
        (minimum.x + maximum.x) * 0.5f,
        minimum.y,
        (minimum.z + maximum.z) * 0.5f);
    const bool lengthRunsAlongX = dimensions.x > dimensions.z;

    for (RawMesh& mesh : rawMeshes)
    {
        for (Vertex& vertex : mesh.vertices)
        {
            vertex.position = (vertex.position - center) * scale;
            if (lengthRunsAlongX)
            {
                vertex.position = glm::vec3(vertex.position.z, vertex.position.y, -vertex.position.x);
                vertex.normal = glm::vec3(vertex.normal.z, vertex.normal.y, -vertex.normal.x);
            }
        }
    }

    for (const RawMesh& rawMesh : rawMeshes)
    {
        Mesh mesh;
        mesh.indexCount = static_cast<int>(rawMesh.indices.size());
        mesh.materialIndex = rawMesh.materialIndex;

        glGenVertexArrays(1, &mesh.vertexArray);
        glGenBuffers(1, &mesh.vertexBuffer);
        glGenBuffers(1, &mesh.indexBuffer);

        glBindVertexArray(mesh.vertexArray);

        glBindBuffer(GL_ARRAY_BUFFER, mesh.vertexBuffer);
        glBufferData(GL_ARRAY_BUFFER, rawMesh.vertices.size() * sizeof(Vertex), rawMesh.vertices.data(), GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.indexBuffer);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, rawMesh.indices.size() * sizeof(unsigned int), rawMesh.indices.data(), GL_STATIC_DRAW);

        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, textureCoordinates)));
        glEnableVertexAttribArray(2);

        meshes.push_back(mesh);
    }

    glBindVertexArray(0);
    std::cout << "Loaded " << path << ": " << meshes.size() << " meshes, "
              << textures.size() << " textures\n";
}

void Model::draw(const Shader& shader, const glm::mat4& transform) const
{
    shader.setMat4("uModel", transform);
    shader.setInt("uBaseColorTexture", 0);

    const auto drawPass = [&](bool blendedPass) {
        for (const Mesh& mesh : meshes)
        {
            const Material& material = materials[mesh.materialIndex];
            if (material.blended != blendedPass)
                continue;

            if (material.doubleSided)
                glDisable(GL_CULL_FACE);
            else
                glEnable(GL_CULL_FACE);

            shader.setVec4("uBaseColorFactor", material.baseColor);

            const bool hasTexture = material.textureIndex >= 0 &&
                material.textureIndex < static_cast<int>(textures.size()) &&
                textures[material.textureIndex] != 0;
            shader.setInt("uHasTexture", hasTexture ? 1 : 0);

            if (hasTexture)
            {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, textures[material.textureIndex]);
            }

            glBindVertexArray(mesh.vertexArray);
            glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
        }
    };

    drawPass(false);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    drawPass(true);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);
}
