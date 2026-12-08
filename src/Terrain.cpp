#include "Terrain.h"

#include "Shader.h"
#include "TerrainChunk.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace
{
std::array<glm::vec4, 6> extractFrustumPlanes(const glm::mat4& vp)
{
    std::array<glm::vec4, 6> planes{};
    const glm::vec4 row0(vp[0][0], vp[1][0], vp[2][0], vp[3][0]);
    const glm::vec4 row1(vp[0][1], vp[1][1], vp[2][1], vp[3][1]);
    const glm::vec4 row2(vp[0][2], vp[1][2], vp[2][2], vp[3][2]);
    const glm::vec4 row3(vp[0][3], vp[1][3], vp[2][3], vp[3][3]);

    planes[0] = row3 + row0;
    planes[1] = row3 - row0;
    planes[2] = row3 + row1;
    planes[3] = row3 - row1;
    planes[4] = row3 + row2;
    planes[5] = row3 - row2;

    for (glm::vec4& plane : planes)
    {
        const float len = glm::length(glm::vec3(plane));
        if (len > 1e-6f)
            plane /= len;
    }
    return planes;
}

bool aabbInFrustum(const std::array<glm::vec4, 6>& planes, const glm::vec3& minB, const glm::vec3& maxB)
{
    for (const glm::vec4& plane : planes)
    {
        const glm::vec3 p(
            plane.x >= 0.0f ? maxB.x : minB.x,
            plane.y >= 0.0f ? maxB.y : minB.y,
            plane.z >= 0.0f ? maxB.z : minB.z);
        if (plane.x * p.x + plane.y * p.y + plane.z * p.z + plane.w < 0.0f)
            return false;
    }
    return true;
}
}

Terrain::Terrain(PhysicsWorld& physics, unsigned int seed)
    : physicsWorld(physics), generator(seed)
{
}

Terrain::~Terrain() = default;

bool Terrain::update(const glm::vec3& cameraPosition)
{
    const int cameraChunkX = static_cast<int>(std::floor(cameraPosition.x / TerrainChunk::size));
    const int cameraChunkZ = static_cast<int>(std::floor(cameraPosition.z / TerrainChunk::size));
    bool modified = false;

    if (!hasCenterChunk || cameraChunkX != centerChunkX || cameraChunkZ != centerChunkZ)
    {
        centerChunkX = cameraChunkX;
        centerChunkZ = cameraChunkZ;
        hasCenterChunk = true;

        for (auto iterator = chunks.begin(); iterator != chunks.end();)
        {
            const auto& [x, z] = iterator->first;
            const bool outsideView =
                x < centerChunkX - viewDistanceX || x > centerChunkX + viewDistanceX ||
                z < centerChunkZ - viewDistanceZ || z > centerChunkZ + viewDistanceZ;

            if (outsideView)
            {
                iterator = chunks.erase(iterator);
                modified = true;
            }
            else
            {
                ++iterator;
            }
        }
    }

    struct PendingChunk
    {
        int x;
        int z;
        int distSq;
        bool core;
    };

    std::vector<PendingChunk> pending;
    for (int z = centerChunkZ - viewDistanceZ; z <= centerChunkZ + viewDistanceZ; ++z)
    {
        for (int x = centerChunkX - viewDistanceX; x <= centerChunkX + viewDistanceX; ++x)
        {
            const auto key = std::make_pair(x, z);
            if (chunks.find(key) == chunks.end())
            {
                const int dx = x - centerChunkX;
                const int dz = z - centerChunkZ;
                const bool isCore = std::abs(dx) <= 1 && std::abs(dz) <= 1;
                pending.push_back({x, z, dx * dx + dz * dz, isCore});
            }
        }
    }

    if (pending.empty())
        return modified;

    std::sort(pending.begin(), pending.end(), [](const PendingChunk& a, const PendingChunk& b) {
        if (a.core != b.core)
            return a.core > b.core;
        return a.distSq < b.distSq;
    });

    int outerBuilt = 0;
    constexpr int maxOuterChunksPerFrame = 2;
    for (const PendingChunk& item : pending)
    {
        if (!item.core && outerBuilt >= maxOuterChunksPerFrame)
            break;

        chunks.emplace(
            std::make_pair(item.x, item.z),
            std::make_unique<TerrainChunk>(item.x, item.z, generator, physicsWorld));
        modified = true;
        if (!item.core)
            ++outerBuilt;
    }

    return modified;
}

float Terrain::heightAt(float x, float z) const
{
    return generator.heightAt(x, z);
}

void Terrain::draw(const Shader& shader, const glm::mat4& viewProjection) const
{
    const auto planes = extractFrustumPlanes(viewProjection);
    std::vector<const TerrainChunk*> visibleChunks;
    visibleChunks.reserve(chunks.size());

    for (const auto& [coordinates, chunk] : chunks)
    {
        if (aabbInFrustum(planes, chunk->minBounds(), chunk->maxBounds()))
            visibleChunks.push_back(chunk.get());
    }

    shader.setInt("uUseSurfaceColor", 0);
    for (const TerrainChunk* chunk : visibleChunks)
        chunk->draw();

    shader.setInt("uUseSurfaceColor", 1);
    shader.setVec3("uSurfaceColor", glm::vec3(0.10f, 0.11f, 0.12f));
    for (const TerrainChunk* chunk : visibleChunks)
        chunk->drawRoad();
}

void Terrain::drawShadow(const Shader& shader) const
{
    shader.setInt("uUseInstancing", 0);
    shader.setInt("uAlphaCutout", 0);
    shader.setMat4("uModel", glm::mat4(1.0f));
    for (const auto& [coordinates, chunk] : chunks)
        chunk->draw();
}
