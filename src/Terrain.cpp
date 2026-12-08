#include "Terrain.h"

#include "Shader.h"
#include "TerrainChunk.h"

#include <cmath>

Terrain::Terrain(PhysicsWorld& physics, unsigned int seed)
    : physicsWorld(physics), generator(seed)
{
}

Terrain::~Terrain() = default;

void Terrain::update(const glm::vec3& cameraPosition)
{
    const int cameraChunkX = static_cast<int>(std::floor(cameraPosition.x / TerrainChunk::size));
    const int cameraChunkZ = static_cast<int>(std::floor(cameraPosition.z / TerrainChunk::size));

    if (hasCenterChunk && cameraChunkX == centerChunkX && cameraChunkZ == centerChunkZ)
        return;

    centerChunkX = cameraChunkX;
    centerChunkZ = cameraChunkZ;
    hasCenterChunk = true;

    for (auto iterator = chunks.begin(); iterator != chunks.end();)
    {
        const auto& [x, z] = iterator->first;
        const bool outsideView =
            x < centerChunkX - viewDistance || x > centerChunkX + viewDistance ||
            z < centerChunkZ - viewDistance || z > centerChunkZ + viewDistance;

        if (outsideView)
            iterator = chunks.erase(iterator);
        else
            ++iterator;
    }

    for (int z = centerChunkZ - viewDistance; z <= centerChunkZ + viewDistance; ++z)
    {
        for (int x = centerChunkX - viewDistance; x <= centerChunkX + viewDistance; ++x)
        {
            const auto key = std::make_pair(x, z);
            if (chunks.find(key) == chunks.end())
                chunks.emplace(key, std::make_unique<TerrainChunk>(x, z, generator, physicsWorld));
        }
    }
}

float Terrain::heightAt(float x, float z) const
{
    return generator.heightAt(x, z);
}

void Terrain::draw(const Shader& shader) const
{
    shader.setInt("uUseSurfaceColor", 0);
    for (const auto& [coordinates, chunk] : chunks)
        chunk->draw();

    shader.setInt("uUseSurfaceColor", 1);
    shader.setVec3("uSurfaceColor", glm::vec3(0.10f, 0.11f, 0.12f));
    for (const auto& [coordinates, chunk] : chunks)
        chunk->drawRoad();
}

void Terrain::drawShadow(const Shader& shader) const
{
    shader.setMat4("uModel", glm::mat4(1.0f));
    for (const auto& [coordinates, chunk] : chunks)
        chunk->draw();
}
