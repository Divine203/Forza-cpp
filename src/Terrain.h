#pragma once

#include "TerrainGenerator.h"

#include <glm/glm.hpp>

#include <map>
#include <memory>
#include <utility>

class PhysicsWorld;
class Shader;
class TerrainChunk;

class Terrain
{
public:
    explicit Terrain(PhysicsWorld& physicsWorld, unsigned int seed = 1337);
    ~Terrain();

    Terrain(const Terrain&) = delete;
    Terrain& operator=(const Terrain&) = delete;

    bool update(const glm::vec3& cameraPosition);
    float heightAt(float x, float z) const;
    void draw(const Shader& shader, const glm::mat4& viewProjection) const;
    void drawShadow(const Shader& shader) const;

private:
    PhysicsWorld& physicsWorld;
    TerrainGenerator generator;
    std::map<std::pair<int, int>, std::unique_ptr<TerrainChunk>> chunks;

    int centerChunkX = 0;
    int centerChunkZ = 0;
    bool hasCenterChunk = false;

    static constexpr int viewDistanceX = 1;
    static constexpr int viewDistanceZ = 3;
};
