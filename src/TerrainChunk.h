#pragma once

#include "Road.h"

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>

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

    static constexpr float size = 128.0f;

private:
    void createMesh(int chunkX, int chunkZ, const TerrainGenerator& generator);
    void createPhysicsBody(int chunkX, int chunkZ, const TerrainGenerator& generator);

    Road road;
    PhysicsWorld* physicsWorld;
    JPH::BodyID physicsBody;
    unsigned int vertexArray = 0;
    unsigned int vertexBuffer = 0;
    unsigned int indexBuffer = 0;
    int indexCount = 0;

    static constexpr int segmentCount = 64;
};
