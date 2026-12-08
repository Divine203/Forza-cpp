#pragma once

#include "Road.h"

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <glm/glm.hpp>

#include <vector>

class PhysicsWorld;
class TerrainGenerator;

class TerrainChunk
{
public:
    TerrainChunk(int chunkX, int chunkZ, const TerrainGenerator& generator, PhysicsWorld& physicsWorld);
    ~TerrainChunk();

    TerrainChunk(const TerrainChunk&) = delete;
    TerrainChunk& operator=(const TerrainChunk&) = delete;

    void draw() const;
    void drawRoad() const;

    const glm::vec3& minBounds() const;
    const glm::vec3& maxBounds() const;

    static constexpr float size = 128.0f;

private:
    void createMesh(int chunkX, int chunkZ, const std::vector<float>& paddedHeights);
    void createPhysicsBody(int chunkX, int chunkZ, const std::vector<float>& paddedHeights);

    Road road;
    PhysicsWorld* physicsWorld;
    JPH::BodyID physicsBody;
    glm::vec3 boundsMin = glm::vec3(0.0f);
    glm::vec3 boundsMax = glm::vec3(0.0f);
    unsigned int vertexArray = 0;
    unsigned int vertexBuffer = 0;
    unsigned int indexBuffer = 0;
    int indexCount = 0;

    static constexpr int segmentCount = 64;
};
