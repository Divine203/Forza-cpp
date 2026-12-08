#include "TerrainChunk.h"

#include "TerrainGenerator.h"

#include "PhysicsLayers.h"
#include "PhysicsWorld.h"

#include <GL/glew.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <glm/glm.hpp>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

TerrainChunk::TerrainChunk(int chunkX, int chunkZ, const TerrainGenerator& generator, PhysicsWorld& physics)
    : road(chunkX, chunkZ, generator), physicsWorld(&physics)
{
    createMesh(chunkX, chunkZ, generator);
    createPhysicsBody(chunkX, chunkZ, generator);
}

TerrainChunk::~TerrainChunk()
{
    if (!physicsBody.IsInvalid())
    {
        physicsWorld->bodyInterface().RemoveBody(physicsBody);
        physicsWorld->bodyInterface().DestroyBody(physicsBody);
    }

    glDeleteVertexArrays(1, &vertexArray);
    glDeleteBuffers(1, &vertexBuffer);
    glDeleteBuffers(1, &indexBuffer);
}

void TerrainChunk::draw() const
{
    glBindVertexArray(vertexArray);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void TerrainChunk::drawRoad() const
{
    road.draw();
}

void TerrainChunk::createMesh(int chunkX, int chunkZ, const TerrainGenerator& generator)
{
    struct Vertex
    {
        glm::vec3 position;
        glm::vec3 normal;
    };

    constexpr int verticesPerRow = segmentCount + 1;
    constexpr float cellSize = size / segmentCount;
    const float startX = chunkX * size;
    const float startZ = chunkZ * size;

    std::vector<Vertex> vertices;
    vertices.reserve(verticesPerRow * verticesPerRow);

    for (int row = 0; row < verticesPerRow; ++row)
    {
        for (int column = 0; column < verticesPerRow; ++column)
        {
            const float x = startX + column * cellSize;
            const float z = startZ + row * cellSize;
            const float y = generator.heightAt(x, z);

            const float leftHeight = generator.heightAt(x - cellSize, z);
            const float rightHeight = generator.heightAt(x + cellSize, z);
            const float lowerHeight = generator.heightAt(x, z - cellSize);
            const float higherHeight = generator.heightAt(x, z + cellSize);
            const glm::vec3 normal = glm::normalize(glm::vec3(
                leftHeight - rightHeight,
                2.0f * cellSize,
                lowerHeight - higherHeight));

            vertices.push_back({glm::vec3(x, y, z), normal});
        }
    }

    std::vector<unsigned int> indices;
    indices.reserve(segmentCount * segmentCount * 6);

    for (int row = 0; row < segmentCount; ++row)
    {
        for (int column = 0; column < segmentCount; ++column)
        {
            const unsigned int topLeft = row * verticesPerRow + column;
            const unsigned int bottomLeft = topLeft + verticesPerRow;

            indices.insert(indices.end(), {
                topLeft, bottomLeft, topLeft + 1,
                topLeft + 1, bottomLeft, bottomLeft + 1
            });
        }
    }

    indexCount = static_cast<int>(indices.size());

    glGenVertexArrays(1, &vertexArray);
    glGenBuffers(1, &vertexBuffer);
    glGenBuffers(1, &indexBuffer);

    glBindVertexArray(vertexArray);

    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
}


void TerrainChunk::createPhysicsBody(int chunkX, int chunkZ, const TerrainGenerator& generator)
{
    constexpr int verticesPerRow = segmentCount + 1;
    constexpr float cellSize = size / segmentCount;
    const float startX = chunkX * size;
    const float startZ = chunkZ * size;

    JPH::VertexList vertices;
    JPH::IndexedTriangleList triangles;
    vertices.reserve(verticesPerRow * verticesPerRow);
    triangles.reserve(segmentCount * segmentCount * 2);

    for (int row = 0; row < verticesPerRow; ++row)
    {
        for (int column = 0; column < verticesPerRow; ++column)
        {
            const float x = startX + column * cellSize;
            const float z = startZ + row * cellSize;
            vertices.emplace_back(x, generator.collisionHeightAt(x, z), z);
        }
    }

    for (int row = 0; row < segmentCount; ++row)
    {
        for (int column = 0; column < segmentCount; ++column)
        {
            const unsigned int topLeft = row * verticesPerRow + column;
            const unsigned int bottomLeft = topLeft + verticesPerRow;
            triangles.emplace_back(topLeft, bottomLeft, topLeft + 1);
            triangles.emplace_back(topLeft + 1, bottomLeft, bottomLeft + 1);
        }
    }

    JPH::MeshShapeSettings shapeSettings(vertices, triangles);
    shapeSettings.SetEmbedded();
    shapeSettings.mBuildQuality = JPH::MeshShapeSettings::EBuildQuality::FavorBuildSpeed;

    JPH::Shape::ShapeResult shapeResult = shapeSettings.Create();
    if (shapeResult.HasError())
        throw std::runtime_error("Could not create terrain collision: " + std::string(shapeResult.GetError().c_str()));

    JPH::BodyCreationSettings bodySettings(
        shapeResult.Get(),
        JPH::RVec3::sZero(),
        JPH::Quat::sIdentity(),
        JPH::EMotionType::Static,
        Layers::NON_MOVING);
    bodySettings.mFriction = 0.9f;
    bodySettings.mRestitution = 0.05f;
    bodySettings.mEnhancedInternalEdgeRemoval = true;

    physicsBody = physicsWorld->bodyInterface().CreateAndAddBody(bodySettings, JPH::EActivation::DontActivate);
    if (physicsBody.IsInvalid())
        throw std::runtime_error("Could not add terrain collision body.");
}
