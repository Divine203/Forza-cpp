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

Model::Model(const std::string& path, Normalization normalization, float targetSize)
{
    load(path, normalization, targetSize);
}

Model::~Model()
{
    for (const Mesh& mesh : meshes)
    {
        glDeleteVertexArrays(1, &mesh.vertexArray);
        glDeleteBuffers(1, &mesh.vertexBuffer);
        glDeleteBuffers(1, &mesh.indexBuffer);
    }

    if (instanceBuffer != 0)
        glDeleteBuffers(1, &instanceBuffer);

    if (!textures.empty())
        glDeleteTextures(static_cast<int>(textures.size()), textures.data());
}

void Model::load(const std::string& path, Normalization normalization, float targetSize)
{
    tinygltf::TinyGLTF loader;
    tinygltf::Model source;
    std::string error;
    std::string warning;

    if (!loader.LoadBinaryFromFile(&source, &error, &warning, path))
        throw std::runtime_error("Could not load " + path + ": " + error);

    if (!warning.empty())
        std::cout << "Model warning: " << warning << '\n';

    auto resolveImageIndex = [&](int textureIndex) -> int {
        if (textureIndex >= 0 && textureIndex < static_cast<int>(source.textures.size()))
        {
            const int imageIndex = source.textures[textureIndex].source;
            if (imageIndex >= 0 && imageIndex < static_cast<int>(source.images.size()))
                return imageIndex;
        }
        return -1;
    };

    std::vector<bool> imageIsSrgb(source.images.size(), false);
    materials.resize(source.materials.size() + 1);
    for (size_t index = 0; index < source.materials.size(); ++index)
    {
        const tinygltf::Material& sourceMaterial = source.materials[index];
        Material& material = materials[index + 1];
        material.doubleSided = sourceMaterial.doubleSided;
        if (normalization == Normalization::Prop)
        {
            material.alphaCutout = sourceMaterial.alphaMode == "MASK" || sourceMaterial.alphaMode == "BLEND";
            material.blended = false;
        }
        else
        {
            material.alphaCutout = sourceMaterial.alphaMode == "MASK";
            material.blended = sourceMaterial.alphaMode == "BLEND";
        }

        const auto& color = sourceMaterial.pbrMetallicRoughness.baseColorFactor;
        if (color.size() == 4)
        {
            material.baseColor = glm::vec4(
                static_cast<float>(color[0]),
                static_cast<float>(color[1]),
                static_cast<float>(color[2]),
                static_cast<float>(color[3]));
        }

        material.metallicFactor = static_cast<float>(sourceMaterial.pbrMetallicRoughness.metallicFactor);
        material.roughnessFactor = static_cast<float>(sourceMaterial.pbrMetallicRoughness.roughnessFactor);

        if (normalization != Normalization::Prop && sourceMaterial.emissiveFactor.size() == 3)
        {
            material.emissiveFactor = glm::vec3(
                static_cast<float>(sourceMaterial.emissiveFactor[0]),
                static_cast<float>(sourceMaterial.emissiveFactor[1]),
                static_cast<float>(sourceMaterial.emissiveFactor[2]));
        }

        material.baseColorTexture = resolveImageIndex(sourceMaterial.pbrMetallicRoughness.baseColorTexture.index);
        if (material.baseColorTexture >= 0)
            imageIsSrgb[material.baseColorTexture] = true;

        material.metallicRoughnessTexture = resolveImageIndex(sourceMaterial.pbrMetallicRoughness.metallicRoughnessTexture.index);

        material.normalTexture = resolveImageIndex(sourceMaterial.normalTexture.index);
        material.normalScale = static_cast<float>(sourceMaterial.normalTexture.scale);

        material.occlusionTexture = resolveImageIndex(sourceMaterial.occlusionTexture.index);
        material.occlusionStrength = static_cast<float>(sourceMaterial.occlusionTexture.strength);

        material.emissiveTexture = resolveImageIndex(sourceMaterial.emissiveTexture.index);
        if (material.emissiveTexture >= 0)
            imageIsSrgb[material.emissiveTexture] = true;

        const auto clearcoatIt = sourceMaterial.extensions.find("KHR_materials_clearcoat");
        if (clearcoatIt != sourceMaterial.extensions.end() && clearcoatIt->second.IsObject())
        {
            const tinygltf::Value& clearcoat = clearcoatIt->second;
            if (clearcoat.Has("clearcoatFactor") && clearcoat.Get("clearcoatFactor").IsNumber())
                material.clearcoatFactor = static_cast<float>(clearcoat.Get("clearcoatFactor").GetNumberAsDouble());
            if (clearcoat.Has("clearcoatRoughnessFactor") && clearcoat.Get("clearcoatRoughnessFactor").IsNumber())
                material.clearcoatRoughnessFactor = static_cast<float>(clearcoat.Get("clearcoatRoughnessFactor").GetNumberAsDouble());
        }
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

        const bool useSrgb = imageIsSrgb[index];
        const GLenum format = (image.component == 4 || image.component == 3) ? GL_RGBA : GL_RED;
        const GLenum internalFormat = (image.component == 4 || image.component == 3)
            ? (useSrgb ? GL_SRGB8_ALPHA8 : GL_RGBA8)
            : GL_R8;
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
                    const bool hasTangents = primitive.attributes.find("TANGENT") != primitive.attributes.end();
                    const std::vector<float> normals = hasNormals
                        ? readFloats(source, primitive.attributes.at("NORMAL"))
                        : std::vector<float>();
                    const std::vector<float> textureCoordinates = hasTextureCoordinates
                        ? readFloats(source, primitive.attributes.at("TEXCOORD_0"))
                        : std::vector<float>();
                    const std::vector<float> tangents = hasTangents
                        ? readFloats(source, primitive.attributes.at("TANGENT"))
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

                        glm::vec4 tangent(0.0f);
                        if (hasTangents)
                        {
                            const glm::vec3 rawTangent(
                                tangents[vertexIndex * 4],
                                tangents[vertexIndex * 4 + 1],
                                tangents[vertexIndex * 4 + 2]);
                            const glm::vec3 transformedTangent = glm::mat3(worldTransform) * rawTangent;
                            const float len = glm::length(transformedTangent);
                            if (len > 1e-6f)
                                tangent = glm::vec4(transformedTangent / len, tangents[vertexIndex * 4 + 3]);
                        }

                        Vertex vertex;
                        vertex.position = glm::vec3(worldTransform * glm::vec4(position, 1.0f));
                        vertex.normal = glm::normalize(normalTransform * normal);
                        vertex.textureCoordinates = textureCoordinate;
                        vertex.tangent = tangent;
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

                    if (!hasTangents && hasTextureCoordinates)
                    {
                        std::vector<glm::vec3> accumTangents(vertexCount, glm::vec3(0.0f));
                        for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
                        {
                            const unsigned int i0 = mesh.indices[i];
                            const unsigned int i1 = mesh.indices[i + 1];
                            const unsigned int i2 = mesh.indices[i + 2];

                            const glm::vec3 e1 = mesh.vertices[i1].position - mesh.vertices[i0].position;
                            const glm::vec3 e2 = mesh.vertices[i2].position - mesh.vertices[i0].position;
                            const glm::vec2 duv1 = mesh.vertices[i1].textureCoordinates - mesh.vertices[i0].textureCoordinates;
                            const glm::vec2 duv2 = mesh.vertices[i2].textureCoordinates - mesh.vertices[i0].textureCoordinates;

                            const float det = duv1.x * duv2.y - duv2.x * duv1.y;
                            if (std::abs(det) < 1e-8f)
                                continue;

                            const float invDet = 1.0f / det;
                            const glm::vec3 t = (e1 * duv2.y - e2 * duv1.y) * invDet;
                            accumTangents[i0] += t;
                            accumTangents[i1] += t;
                            accumTangents[i2] += t;
                        }

                        for (size_t v = 0; v < vertexCount; ++v)
                        {
                            const glm::vec3& n = mesh.vertices[v].normal;
                            glm::vec3 t = accumTangents[v] - n * glm::dot(n, accumTangents[v]);
                            const float len = glm::length(t);
                            if (len > 1e-6f)
                                mesh.vertices[v].tangent = glm::vec4(t / len, 1.0f);
                        }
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
    const float referenceExtent = normalization == Normalization::Prop
        ? dimensions.y
        : std::max(dimensions.x, dimensions.z);
    if (referenceExtent <= 0.0f)
        throw std::runtime_error("The model has invalid dimensions: " + path);

    const float scale = targetSize / referenceExtent;
    const glm::vec3 center(
        (minimum.x + maximum.x) * 0.5f,
        minimum.y,
        (minimum.z + maximum.z) * 0.5f);
    const bool lengthRunsAlongX = normalization == Normalization::Vehicle && dimensions.x > dimensions.z;

    for (RawMesh& mesh : rawMeshes)
    {
        for (Vertex& vertex : mesh.vertices)
        {
            vertex.position = (vertex.position - center) * scale;
            if (lengthRunsAlongX)
            {
                vertex.position = glm::vec3(vertex.position.z, vertex.position.y, -vertex.position.x);
                vertex.normal = glm::vec3(vertex.normal.z, vertex.normal.y, -vertex.normal.x);
                vertex.tangent = glm::vec4(vertex.tangent.z, vertex.tangent.y, -vertex.tangent.x, vertex.tangent.w);
            }
        }
    }

    // Batch primitives sharing the same material into a single mesh to minimize draw calls
    std::vector<RawMesh> batchedMeshes(materials.size());
    for (size_t i = 0; i < batchedMeshes.size(); ++i)
        batchedMeshes[i].materialIndex = static_cast<int>(i);

    for (const RawMesh& rawMesh : rawMeshes)
    {
        RawMesh& target = batchedMeshes[rawMesh.materialIndex];
        const unsigned int vertexOffset = static_cast<unsigned int>(target.vertices.size());
        target.vertices.insert(target.vertices.end(), rawMesh.vertices.begin(), rawMesh.vertices.end());
        target.indices.reserve(target.indices.size() + rawMesh.indices.size());
        for (unsigned int idx : rawMesh.indices)
            target.indices.push_back(vertexOffset + idx);
    }

    if (normalization == Normalization::Prop)
    {
        glGenBuffers(1, &instanceBuffer);
        glBindBuffer(GL_ARRAY_BUFFER, instanceBuffer);
        glBufferData(GL_ARRAY_BUFFER, sizeof(glm::mat4), nullptr, GL_DYNAMIC_DRAW);
    }

    for (const RawMesh& rawMesh : batchedMeshes)
    {
        if (rawMesh.indices.empty())
            continue;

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
        glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, tangent)));
        glEnableVertexAttribArray(3);

        if (instanceBuffer != 0)
        {
            glBindBuffer(GL_ARRAY_BUFFER, instanceBuffer);
            for (int col = 0; col < 4; ++col)
            {
                const unsigned int location = 4 + col;
                glEnableVertexAttribArray(location);
                glVertexAttribPointer(
                    location,
                    4,
                    GL_FLOAT,
                    GL_FALSE,
                    sizeof(glm::mat4),
                    reinterpret_cast<void*>(static_cast<size_t>(col) * sizeof(glm::vec4)));
                glVertexAttribDivisor(location, 1);
            }
        }

        meshes.push_back(mesh);
    }

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
    std::cout << "Loaded " << path << ": " << meshes.size() << " meshes, "
              << textures.size() << " textures\n";
}

void Model::bindMaterial(const Shader& shader, const Material& material) const
{
    auto bindMaterialTexture = [&](int textureIndex, int unit, const char* hasFlagName) {
        const bool hasTexture = textureIndex >= 0 &&
            textureIndex < static_cast<int>(textures.size()) &&
            textures[textureIndex] != 0;
        shader.setInt(hasFlagName, hasTexture ? 1 : 0);
        if (hasTexture)
        {
            glActiveTexture(GL_TEXTURE0 + unit);
            glBindTexture(GL_TEXTURE_2D, textures[textureIndex]);
        }
    };

    if (material.doubleSided)
        glDisable(GL_CULL_FACE);
    else
        glEnable(GL_CULL_FACE);

    shader.setVec4("uBaseColorFactor", material.baseColor);
    shader.setVec3("uEmissiveFactor", material.emissiveFactor);
    shader.setFloat("uMetallicFactor", material.metallicFactor);
    shader.setFloat("uRoughnessFactor", material.roughnessFactor);
    shader.setFloat("uNormalScale", material.normalScale);
    shader.setFloat("uOcclusionStrength", material.occlusionStrength);
    shader.setFloat("uClearcoatFactor", material.clearcoatFactor);
    shader.setFloat("uClearcoatRoughnessFactor", material.clearcoatRoughnessFactor);
    shader.setInt("uIsBlended", material.blended ? 1 : 0);
    shader.setInt("uAlphaCutout", material.alphaCutout ? 1 : 0);

    bindMaterialTexture(material.baseColorTexture, 0, "uHasBaseColorTexture");
    bindMaterialTexture(material.metallicRoughnessTexture, 1, "uHasMetallicRoughnessTexture");
    bindMaterialTexture(material.normalTexture, 2, "uHasNormalTexture");
    bindMaterialTexture(material.occlusionTexture, 3, "uHasOcclusionTexture");
    bindMaterialTexture(material.emissiveTexture, 4, "uHasEmissiveTexture");
}

void Model::draw(const Shader& shader, const glm::mat4& transform) const
{
    shader.setInt("uUseInstancing", 0);
    shader.setMat4("uModel", transform);
    shader.setInt("uBaseColorTexture", 0);
    shader.setInt("uMetallicRoughnessTexture", 1);
    shader.setInt("uNormalTexture", 2);
    shader.setInt("uOcclusionTexture", 3);
    shader.setInt("uEmissiveTexture", 4);

    const auto drawPass = [&](bool blendedPass) {
        for (const Mesh& mesh : meshes)
        {
            const Material& material = materials[mesh.materialIndex];
            if (material.blended != blendedPass)
                continue;

            bindMaterial(shader, material);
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

    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);
}

void Model::drawShadow(const Shader& shader, const glm::mat4& transform) const
{
    shader.setInt("uUseInstancing", 0);
    shader.setInt("uAlphaCutout", 0);
    shader.setMat4("uModel", transform);

    for (const Mesh& mesh : meshes)
    {
        const Material& material = materials[mesh.materialIndex];
        if (material.blended)
            continue;

        if (material.doubleSided)
            glDisable(GL_CULL_FACE);
        else
            glEnable(GL_CULL_FACE);

        glBindVertexArray(mesh.vertexArray);
        glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
    }

    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);
}

void Model::uploadInstances(const std::vector<glm::mat4>& transforms)
{
    if (instanceBuffer == 0 || transforms.empty())
        return;

    glBindBuffer(GL_ARRAY_BUFFER, instanceBuffer);
    const int count = static_cast<int>(transforms.size());
    if (count > uploadedInstanceCapacity)
    {
        glBufferData(GL_ARRAY_BUFFER, count * sizeof(glm::mat4), transforms.data(), GL_DYNAMIC_DRAW);
        uploadedInstanceCapacity = count;
    }
    else
    {
        glBufferSubData(GL_ARRAY_BUFFER, 0, count * sizeof(glm::mat4), transforms.data());
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Model::drawInstanced(const Shader& shader, int instanceCount) const
{
    if (instanceCount <= 0 || instanceBuffer == 0)
        return;

    shader.setInt("uUseInstancing", 1);
    shader.setInt("uBaseColorTexture", 0);
    shader.setInt("uMetallicRoughnessTexture", 1);
    shader.setInt("uNormalTexture", 2);
    shader.setInt("uOcclusionTexture", 3);
    shader.setInt("uEmissiveTexture", 4);

    for (const Mesh& mesh : meshes)
    {
        const Material& material = materials[mesh.materialIndex];
        bindMaterial(shader, material);

        if (material.alphaCutout)
            glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
        else
            glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);

        glBindVertexArray(mesh.vertexArray);
        glDrawElementsInstanced(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr, instanceCount);
    }

    glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);
}

void Model::drawShadowInstanced(const Shader& shader, int instanceCount) const
{
    if (instanceCount <= 0 || instanceBuffer == 0)
        return;

    shader.setInt("uUseInstancing", 1);
    shader.setInt("uBaseColorTexture", 0);

    for (const Mesh& mesh : meshes)
    {
        const Material& material = materials[mesh.materialIndex];
        if (material.doubleSided)
            glDisable(GL_CULL_FACE);
        else
            glEnable(GL_CULL_FACE);

        const bool hasCutoutTex = material.alphaCutout &&
            material.baseColorTexture >= 0 &&
            material.baseColorTexture < static_cast<int>(textures.size()) &&
            textures[material.baseColorTexture] != 0;
        shader.setInt("uAlphaCutout", hasCutoutTex ? 1 : 0);
        if (hasCutoutTex)
        {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, textures[material.baseColorTexture]);
        }

        glBindVertexArray(mesh.vertexArray);
        glDrawElementsInstanced(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr, instanceCount);
    }

    shader.setInt("uAlphaCutout", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);
}
